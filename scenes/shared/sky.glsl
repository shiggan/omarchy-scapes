// Six padded cube faces. Each cell contains up to eight catalogue entries,
// closest first. Decode exact local coordinates before filtering the PSF.
vec3 catalogue(vec3 ray, vec2 offset, vec2 pixelSize) {
    vec3 a = abs(ray);
    int axis = a.x >= max(a.y,a.z) ? 0 : (a.y >= a.z ? 1 : 2);
    vec3 q = axis == 0 ? ray.yzx : (axis == 1 ? ray.zxy : ray);
    float face = float(axis*2) + step(q.z,0.);
    vec2 p = (q.xy/abs(q.z)+1.)*64.;
    vec2 cell = clamp(floor(p),vec2(0.),vec2(127.));
    vec2 uv = vec2(cell.x*16.,cell.y+face*128.);
    vec3 light = vec3(0.);
    for (int i=0; i<8; ++i) {
        vec2 at = uv+vec2(float(i)*2.+.5,.5);
        vec3 b = floor(textureLod(starMap,(at+vec2(1,0))/vec2(2048,768),0.).rgb*255.+.5);
        if (b.y == 0.) break;
        float mag = b.y/30.-2.;
        if (mag > magnitude) continue;
        vec3 c = floor(textureLod(starMap,at/vec2(2048,768),0.).rgb*255.+.5);
        vec2 pos = cell+(c.xz*256.+vec2(c.y,b.x))/21845.-1.;
        vec3 star = vec3(pos/64.-1.,sign(q.z));
        star = axis == 0 ? star.zxy : (axis == 1 ? star.yzx : star);
        vec3 camera = star*mat3(cameraToWorld);
        if (camera.z >= 0.) continue;
        vec2 delta = (offset+focal*camera.xy/camera.z)/pixelSize;
        float d = dot(delta,delta);
        float flux = exp2(-.57*mag);
        vec3 tint = mix(vec3(.58,.76,1.),vec3(1.,.63,.35),smoothstep(25.,210.,b.z));
        tint += vec3(.17)*exp(-pow(abs(b.z-95.)/48.,2.));
        light += tint*flux*(3.6*exp(-d/(.87+.66*flux))+.21*exp(-d/7.));
    }
    // Galactic north pole and Galactic centre in EQJ.
    float lat = dot(ray,vec3(-.867666,-.198076,.455984));
    float bulge = max(0.,dot(ray,vec3(-.054876,-.873437,-.483835)));
    float band = exp(-37.*lat*lat)*(.55+bulge*bulge)-.3*exp(-550.*lat*lat);
    return stars*light+milkyWay*band*vec3(.047,.052,.075);
}

vec3 material(int i) {
    if (i==1) return vec3(.78,.75,.71);
    if (i==2) return vec3(.26,.62,1.);
    if (i==5) return vec3(1.,.49,.29);
    if (i>=8) return vec3(.39,.74,1.);
    return vec3(1.,.87,.69);
}

// Object columns contain observer-relative EQJ centres and radii, both
// in host radii. Keep the nearest positive intersection, including transits.
vec3 astronomicalSky(vec2 offset, GlobeHit hit, vec3 background, out bool foreground) {
    foreground = false;
    vec3 ray = mat3(cameraToWorld)*normalize(vec3(offset,-focal));
    float pixel = max(1e-7,max(length(dFdx(ray)),length(dFdy(ray))));
    vec2 pixelSize = max(vec2(1e-7),fwidth(offset));
    if (skyMode != 2.) return background;
    vec3 color = background;
    if (hit.radius >= 1.-fwidth(hit.radius)) color += catalogue(ray,offset,pixelSize);
    float depth = hit.radius < 1. ? hit.depth : 1e12;
    for (int i=0;i<10;++i) {
        vec4 obj = i<4 ? nearby[i] : (i<8 ? outerBodies[i-4] : ice[i-8]);
        if (obj.w<=0.) continue;
        float t = dot(obj.xyz,ray);
        if (t<=0.) continue;
        vec3 miss = ray*t-obj.xyz;
        float r = length(miss);
        float width = pixel*t;
        if (r > obj.w+2.*width) continue;
        float chord = sqrt(max(0.,obj.w*obj.w-r*r));
        if (t-chord >= depth) continue;
        float coverage = 1.-smoothstep(obj.w-.5*width,obj.w+.5*width,r);
        vec3 normal = (miss-chord*ray)/obj.w;
        vec3 sun = i==0 ? -ray : normalize(nearby[0].xyz-obj.xyz);
        float phaseLight = .5-.5*dot(sun,ray);
        vec3 disc = material(i)*(.035+sqrt(max(0.,dot(normal,sun))));
        if ((i==1 || i==2) && obj.w > 2.*width) {
            vec3 local = mat3(i==1 ? worldToMoon : worldToEarth)*normal;
            vec2 uv = vec2(fract(.5+atan(local.x,local.z)/tau),.5-asin(clamp(local.y,-1.,1.))*2./tau);
            float lod = max(0.,log2(163.*width/obj.w));
            vec3 base = i==1 ? textureLod(moonMap,uv,lod).rgb : textureLod(earthMap,uv,lod).rgb;
            if (i==2) base += vec3(.04,.13,.24)+vec3(.24,.51,.87)*pow(max(0.,1.+dot(normal,ray)),3.);
            disc = base*(.06+1.22*sqrt(max(0.,dot(normal,sun))));
        }
        if (i==0) disc = vec3(1.,.96,.81);
        if (obj.w < .65*width) {
            coverage = exp(-r*r/(width*width));
            disc = material(i)*(.12+phaseLight);
        }
        if (coverage<=.001) continue;
        color = mix(color,disc,coverage);
        depth = t-chord;
        foreground = hit.radius < 1. || t-chord < orbitDistance-1.;
    }
    return color;
}

float earthHash(vec2 p) {
    vec3 q = fract(p.xyx * vec3(.1031,.1030,.0973));
    q += dot(q,q.yzx + 33.33);
    return fract((q.x+q.y)*q.z);
}
vec3 lunarHash(vec2 cell) {
    vec3 p = fract(cell.xyx * vec3(.1031,.1030,.0973));
    p += dot(p,p.yxz + 33.33);
    return fract((p.xxy + p.yzz) * p.zyx);
}

// Each star stays in place as the sky darkens. Fainter stars emerge first
// in the diffuse belt, the brighter ones remain visible even at full moon.
vec3 field(vec2 p, float scale, float exposure, float pixel) {
    vec2 grid = p * scale;
    vec3 seed = lunarHash(floor(grid));
    float brightness = smoothstep(.94 - .49 * exposure, 1., seed.z);
    vec2 delta = (fract(grid) - .14 - .72*seed.xy) / scale;
    float r2 = dot(delta,delta);
    float radius = (.012 + .017*brightness) / scale;
    float variance = radius*radius + .32*pixel*pixel;
    float core = exp(-r2/variance) * radius*radius/variance;
    float glow = .065*exp(-r2/(16.*variance));
    vec3 tint = mix(vec3(.60,.76,1.),vec3(1.,.87,.70),seed.x);
    return tint * brightness * (core + glow);
}

vec3 lunarSky(vec2 p, float pixel, float r, float lit, float night) {
    vec3 sky;
    float band = p.y + .38*p.x - .14 + .045*sin(p.x*7.);
    float dust = exp(-17.*band*band);
    float exposure = .18 + night*(.37+.45*dust);
    vec3 light = field(p,92.,exposure,pixel) * .46
           + field(p+1.7,41.,exposure*.64,pixel) * .75
           + field(p-2.2,18.,exposure*.32,pixel) * 1.08;
    float edge = max(0.,r-1.);
    sky = vec3(.009,.016,.035) + vec3(.012,.020,.036)*dust*(.25+night)*stars;
    sky *= 1.-.46*smoothstep(.25,1.05,length(p));
    sky += vec3(.11,.135,.17)*lit*(.44*exp(-edge*2.9)+.20*exp(-edge*13.));
    sky += light * (.68 + .67*night) * stars;
    return sky;
}
vec3 earthSky(vec2 p, float pixel) {
    vec2 grid = p*38.;
    float seed = earthHash(floor(grid));
    vec2 offset = fract(grid)-.2-.6*vec2(earthHash(floor(grid)+3.),earthHash(floor(grid)-8.));
    float width = .00065+pow(25.*pixel,2.);
    return stars*vec3(.76,.86,1.)*smoothstep(.82,1.,seed)*.00053/width*exp(-dot(offset,offset)/width);
}
