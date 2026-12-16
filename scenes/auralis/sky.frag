#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140,binding = 0) uniform Params {
    mat4 qt_Matrix;
    float qt_Opacity;
    float phase;
    float aspect;
    vec4 viewport;
    float turn;
    float kp;
    float particleEnergy;
    float south;
    float moonlight;
    float haze;
    float elevation;
    float steve;
};
#include "../shared/field.glsl"

float stars(vec2 p, float scale) {
    vec2 cell = floor(p*scale);
    vec2 d = fract(p*scale)-.15-.7*vec2(hash(cell),hash(cell+34.));
    float a = hash(cell+8.5);
    float pixel = fwidth(p.y)*scale;
    float r = .0009+.35*pixel*pixel;
    return smoothstep(.86,1.,a)*exp(-dot(d,d)/r)*.0012/r;
}

// Integrate thin emitting sheets along the line of sight. Each sample
// intersects a different altitude. Fine rays share a magnetic inclination.
vec3 curtain(vec2 p, float k, float t, float seed) {
    float e = particleEnergy;
    vec3 sum = vec3(0.);
    float drift = sin(t*3.+seed)*.12 + k*(.11*cos(7.*t+seed)+.033*sin(21.*t));
    float h = p.y + .36 - .1*k + seed*.018;
    float x = (p.x-.22*h)/(1.+.38*h) + seed*2.;
    float waves = sin(4.*x+t*2.) + .45*sin(9.*x-t*5.+seed);
    float axis = .65+.17*waves + .14*sin(3.*x+drift*5.+seed);
    float flow = x+drift+.055*sin(10.*x+4.*t)
               + .017*sin(13.*x+5.*h+sin(t*4.)*2.);
    float ripple = fbm(vec2(flow*9.,sin(t*5.)+seed))-.5;
    for(int i=0;i<18;++i) {
        float z = float(i)/17.;
        float u = flow + .24*z;
        float fold = z-axis + .13*sin(13.*u+z*6.+2.*t)
                     + .064*sin(24.*u-z*11.+5.*t);
        float sheet = bell(fold*10.)+.17*bell(fold*4.);
        float base = .09+.39*z+.045*waves-.074*e+.095*ripple;
        float alt = (h-base)/(.28+.19*k);
        float ray = noise(vec2(u*67.+.9*sin(t*11.+u*8.), seed+z*4.+sin(t*5.)));
        float fine = noise(vec2(u*259.+3.*sin(t*8.), z*12.));
        float striation = (.27+1.55*ray*ray)*(.39+fine);
        float edge = smoothstep(-.07,.035,alt);
        float green = edge*(1.+.44*bell((alt-.055)*15.))*exp(-max(0.,alt)*(3.8-1.4*k))*(.32+.88*e);
        float red = bell((alt-.60)*2.1)*(.08+.52*(1.-e));
        float violet = bell((alt+.012)*18.)*e*e;
        vec3 light = vec3(.19,1.18,.41)*green + vec3(.79,.095,.24)*red
                   + vec3(.72,.07,.48)*violet + vec3(.04,.21,.27)*bell((alt-.34)*4.);
        sum += sheet*light*(striation+.12)*(.42+.58*z);
    }
    return sum*(.10+.59*k)*(.55+.45*noise(vec2(flow*4.,seed+cos(t*2.))));
}

void main() {
    vec2 p = position();
    p.y += elevation;
    if (south>.5) p.x = -p.x+.73;
    float k = kp/9.;
    float t = tau*phase;
    float horizon = exp(-3.8*max(0.,p.y+.4));
    vec3 sky = vec3(.009,.018,.055)+vec3(.04,.098,.15)*horizon;
    sky += moonlight*vec3(.10,.15,.22)*(.4+horizon);
    sky += (stars(p,49.)+.48*stars(p,108.))*(1.-moonlight*.7)*vec3(.81,.9,1.);
    vec3 glow = curtain(p,k,t,0.) + (.18+.58*k)*curtain(p,k,t,3.6);
    // An independent narrow arc and intermittent green picket fence.
    float event = steve>1.5 ? 1. : steve*smoothstep(.947,.995,cos(t-4.7));
    float y = p.y-.23+.16*p.x*p.x-.10*p.x-.04*sin(t*2.);
    float bars = pow(.5+.5*cos(137.*(p.x-.24*y)+11.*t+sin(19.*p.x)),6.);
    glow += event*(vec3(.75,.38,.89)*(.64*bell(y*71.)+.18*bell(y*23.))
        + vec3(.21,.97,.48)*bars*bell((y+.076)*21.)*smoothstep(.28,.7,noise(vec2(p.x*7.,cos(t)))));
    sky += 1.-exp(-glow);
    float veil = smoothstep(.2,.85,fbm(p*vec2(2.,6.)+vec2(sin(t),cos(t))*.4));
    sky = mix(sky,vec3(.085,.116,.17)+moonlight*.19,haze*(.37+.63*veil));
    // Distant ridgelines and a darker, closer shore.
    for(int i=0;i<2;i++) {
        float j=float(i);
        float ridge = -.47-.07*j + (.24-.06*j)*fbm(vec2(p.x*(3.+j),13.+7.*j));
        float snow = fbm(vec2(p.x*32.+p.y*17.,p.y*14.));
        vec3 rock = vec3(.016,.029,.05)*(1.-.8*j);
        rock += vec3(.38,.57,.72)*(.09+moonlight*.6)*smoothstep(.39,.68,snow)
                *smoothstep(-.09,0.,p.y-ridge)*(1.-j);
        sky = mix(sky,rock,1.-smoothstep(-.001,.001,p.y-ridge));
    }
    fragColor = vec4(sky,1.)*qt_Opacity;
}
