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
    float mistPalette;
    float density;
    float curl;
    float wisps;
    float drift;
    float mistScale;
    float motes;
    float lightX;
    float lightY;
};
#include "../shared/field.glsl"

// Advect each depth at a different speed. Crossfade two translated fields
// so the drift loops without reversing or snapping at the end of a cycle.
float cloud(vec2 p, float t, float depth) {
    vec2 q = p*vec2(1.1,2.) + depth*13.2;
    vec2 wind = vec2(3.*drift, .16)*t;
    vec2 orbit = vec2(cos(t*tau),sin(t*tau));
    q -= wind;
    q += .22*orbit;
    vec2 warp = vec2(fbm(q+.28*orbit),fbm(q+5.4-.33*orbit))-.5;
    q += (curl*1.7+.08)*warp;
    q += .24*vec2(fbm(q*2.3),fbm(q*2.5+1.7));
    float f = fbm(q*1.7);
    float filament = abs(f-.51);
    float lace = .45*bell(10.*filament)+.44*bell(38.*filament)+.20*bell(112.*filament);
    float bank = smoothstep(.12,.86,f);
    return mix(bank, lace, wisps)*smoothstep(.03,.68,.42+warp.y+warp.x*.35);
}

float flecks(vec2 p, float t, float size) {
    vec2 cell = floor(p*size);
    vec2 f = fract(p*size)-.5;
    float h = hash(cell);
    float a = t+tau*h;
    f += .32*vec2(sin(a),cos(2.*a+cell.x));
    float r2 = dot(f,f);
    return smoothstep(.78,1.,h)*(.58+.42*sin(a*3.))*(exp(-r2*1250.)+.12*exp(-r2*84.));
}

void main() {
    vec2 p = position();
    float t = tau*phase;
    vec2 light = vec2((lightX-.5)*aspect,.5-lightY);
    float distanceToLight = length(p-light);
    float illumination = exp(-2.8*distanceToLight);
    vec3 dark = vec3(.018,.023,.064);
    vec3 shade = vec3(.23,.24,.56);
    vec3 lit = vec3(.55,.95,1.);
    if(mistPalette>.5) {
        dark=vec3(.051,.012,.036); shade=vec3(.68,.14,.16); lit=vec3(1.,.74,.38);
    }
    if(mistPalette>1.5) {
        dark=vec3(.006,.04,.058); shade=vec3(.035,.45,.45); lit=vec3(.71,1.,.77);
    }
    if(mistPalette>2.5) {
        dark=vec3(.036,.012,.062); shade=vec3(.5,.12,.58); lit=vec3(1.,.64,.79);
    }
    vec3 color = dark+lit*.15*illumination;
    for(int i=0;i<3;i++) {
        float z = float(i);
        vec2 q = (p-light*.07*z)*(1.7-.4*z)/mistScale;
        float u = fract(phase*(2.+z)+z*.37);
        float f = mix(cloud(q,u,z),cloud(q,u-1.,z),smoothstep(.15,.85,u));
        float beam = exp(-1.6*abs(p.y-light.y+.32*(p.x-light.x)+.15*sin(p.x*4.+t+z)));
        float alpha = 1.-exp(-density*f*(.7+beam*1.4));
        vec3 scattering = mix(shade,lit,clamp(.18*beam+illumination+.12*z,0.,1.));
        color = color*(1.-.47*alpha)+alpha*scattering*(.54+1.24*illumination);
    }
    color += lit*motes*(flecks(p,t,21.)+.42*flecks(p,2.*t,44.));
    fragColor = vec4(color,1.)*qt_Opacity;
}
