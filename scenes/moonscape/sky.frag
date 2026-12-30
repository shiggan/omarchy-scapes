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
    vec2 center;
    float heading;
    float tilt;
    float latitude;
    float longitude;
    float turn;
    float diameter;
    float earthshine;
    float stars;
#include "../shared/sky_uniforms.glsl"
};
layout(binding = 1) uniform sampler2D albedo;
layout(binding = 2) uniform sampler2D relief;

const float tau = 6.28318530718;
layout(binding = 3) uniform sampler2D starMap;
layout(binding = 4) uniform sampler2D earthMap;
layout(binding = 5) uniform sampler2D moonMap;
#include "../shared/camera.glsl"
#include "../shared/sky.glsl"

void main() {
    vec2 local = qt_TexCoord0;
    if (turn == 90.) local = vec2(1.-local.y, local.x);
    if (turn == 180.) local = 1.-local;
    if (turn == 270.) local = vec2(local.y, 1.-local.x);
    vec2 desktop = viewport.xy + local*viewport.zw;
    vec2 p = (desktop-.5)*vec2(aspect,1.);
    float pixel = fwidth(p.y);
    float a = phase*tau;
    vec2 sun = vec2(sin(a),-cos(a));
    if (physicalLight > 0.) sun = solarDirection.xz;
    float lit = .5+.5*(physicalLight > 0. ? dot(solarDirection,normalize(vec3(0.,sin(radians(latitude)),cos(radians(latitude))))) : sun.y);
    float night = pow(1.-lit,2.);
    float radius = .5*diameter*min(1.,aspect);
    vec2 offset = (desktop-center)*vec2(aspect,-1.);
    GlobeHit hit = intersectGlobe(offset,radius,tilt,heading,latitude);
    float r = hit.radius;
    float aa = max(1e-6,fwidth(r));
    vec3 sky = vec3(0.);
    if (r > 1.-aa) {
        if (skyMode == 1.) sky = lunarSky(p,pixel,r,lit,night);
        else sky = vec3(.009,.016,.035)+vec3(.05,.06,.08)*lit*exp(-max(0.,r-1.)*3.);
    }

    bool front;
    sky = astronomicalSky(offset,hit,sky,front);
    vec2 uv,dx,dy;
    vec3 n = hit.normal;
    globeCoordinates(n,longitude,uv,dx,dy);
    vec3 moon = vec3(0.);
    if (r < 1.+aa) {
        vec3 base = textureGrad(albedo,uv,dx,dy).rgb;
        vec3 angles = (textureGrad(relief,uv,dx,dy).rgb*255.-128.)/127.;
        float c = max(.001,length(n.xz));
        vec2 radial = n.xz/c;
        float up = dot(sun,radial);
        float east = dot(sun,vec2(radial.y,-radial.x));
        float horizon = east > 0. ? angles.g : angles.b;
        float visibility = smoothstep(-.021,.021,up - sin(horizon));
        float incidence = max(0.,up*cos(angles.r)-east*sin(angles.r));
        // Lunar soil backscatters, keeping the full disc bright at the limb.
        float mu = c*incidence;
        if (physicalLight > 0.) {
            float solar = dot(solarDirection,n);
            visibility = smoothstep(-.021,.021,solar-sin(horizon));
            mu = max(0.,solar*cos(angles.r)-east*sin(angles.r));
        }
        float viewEast = dot(hit.eye.xz,vec2(radial.y,-radial.x));
        float facing = max(0.,hit.facing*cos(angles.r)-viewEast*sin(angles.r));
        float direct = visibility*sqrt(1.65*mu/(mu+facing+.022))*(.84+.20*lit);
        float bounce = earthshine*(.26+.74*night)*(.7+.3*hit.facing);
        vec3 rock = clamp((base-.63)*1.22+.63,0.,1.);
        moon = rock*(vec3(1.02,1.01,1.)*direct + vec3(.55,.73,1.)*bounce);
    }
    // Roll off highlights on sun-facing slopes without clipping the maria.
    vec3 excess = max(moon-.82,vec3(0.));
    moon = min(moon,vec3(.82)) + excess/(1.+5.56*excess);
    vec3 color = front ? sky : mix(moon,sky,smoothstep(1.-.57*aa,1.+.57*aa,r));
    fragColor = vec4(color,1.)*qt_Opacity;
}
