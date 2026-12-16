#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140,binding = 0) uniform Params {
    mat4 qt_Matrix;
    float qt_Opacity;
    float phase;
    float aspect;
    float diameter;
    float earthshine;
    float stars;
};
layout(binding = 1) uniform sampler2D albedo;
layout(binding = 2) uniform sampler2D relief;

const float tau = 6.28318530718;

vec3 hash(vec2 cell) {
    vec3 p = fract(cell.xyx * vec3(.1031,.1030,.0973));
    p += dot(p,p.yxz + 33.33);
    return fract((p.xxy + p.yzz) * p.zyx);
}

// Each star stays in place as the sky darkens. Fainter stars appear first
// in the diffuse belt, the brighter ones remain visible even at full moon.
vec3 field(vec2 p, float scale, float exposure, float pixel) {
    vec2 grid = p * scale;
    vec3 seed = hash(floor(grid));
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

void main() {
    vec2 p = (qt_TexCoord0-.5)*vec2(aspect,1.);
    float pixel = fwidth(p.y);
    float a = phase*tau;
    vec2 sun = vec2(sin(a),-cos(a));
    float lit = .5+.5*sun.y;
    float night = pow(1.-lit,2.);
    float radius = .5*diameter*min(1.,aspect);
    vec2 q = p / radius;
    float r = length(q);
    float aa = pixel/radius;
    vec3 sky = vec3(0.);
    if (r > 1.-aa) {
        float band = p.y + .38*p.x - .14 + .045*sin(p.x*7.);
        float dust = exp(-17.*band*band);
        float exposure = .1 + night*(.45+.45*dust);
        vec3 light = field(p,92.,exposure,pixel) * .46
                   + field(p+1.7,41.,exposure*.64,pixel) * .75
                   + field(p-2.2,18.,exposure*.32,pixel) * 1.08;
        float edge = max(0.,r-1.);
        sky = vec3(.009,.016,.035) + vec3(.012,.020,.036)*dust*(.25+night)*stars;
        sky *= 1.-.46*smoothstep(.25,1.05,length(p));
        sky += vec3(.11,.135,.17)*lit*(.44*exp(-edge*2.9)+.20*exp(-edge*13.));
        sky += light * (.45 + .9*night) * stars;
    }

    vec3 moon = vec3(0.);
    if (r < 1.+aa) {
        // Tilt the entire disc including the light path.
        vec2 m = mat2(.970296,.241922,-.241922,.970296)*q;
        vec2 uv = .5+.5*m;
        vec3 base = texture(albedo,uv).rgb;
        vec3 angles = (texture(relief,uv).rgb*255.-128.)/127.;
        float z = sqrt(max(0.,1.-dot(m,m)));
        float c = max(.001,length(vec2(m.x,z)));
        vec2 radial = vec2(m.x,z)/c;
        float up = dot(sun,radial);
        float east = dot(sun,vec2(radial.y,-radial.x));
        float horizon = east > 0. ? angles.g : angles.b;
        float visibility = smoothstep(-.013,.013,up - sin(horizon));
        float incidence = max(0.,up*cos(angles.r)-east*sin(angles.r));
        // Lunar soil backscatters, keeping the full disc bright at the limb.
        float mu = c*incidence;
        float direct = visibility*sqrt(1.72*mu/(mu+z+.024))*(.87+.18*lit);
        float bounce = earthshine*(.26+.74*night)*(.7+.3*z);
        vec3 rock = clamp((base-.63)*1.22+.63,0.,1.);
        moon = rock*(vec3(1.06,1.035,1.)*direct + vec3(.55,.73,1.)*bounce);
    }
    vec3 color = mix(moon,sky,smoothstep(1.-.57*aa,1.+.57*aa,r));
    fragColor = vec4(color,1.)*qt_Opacity;
}
