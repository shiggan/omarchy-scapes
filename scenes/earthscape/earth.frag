#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140,binding = 0) uniform Params {
    mat4 qt_Matrix;
    float qt_Opacity;
    float aspect;
    vec4 viewport;
    float turn;
    vec2 center;
    float diameter;
    float heading;
    float tilt;
    float latitude;
    float longitude;
    float sunMode;
    float sunAngle;
    float declination;
    float twilight;
    float cityLights;
    float atmosphere;
    float stars;
    float drift;
    float opacityCloud;
    float flashBrightness;
    float flashFrequency;
    float stormCoverage;
    float stormTime;
    float observed;
#include "../shared/sky_uniforms.glsl"
};
layout(binding = 1) uniform sampler2D surface;
layout(binding = 2) uniform sampler2D night;
layout(binding = 3) uniform sampler2D weather;
layout(binding = 4) uniform sampler2D stormMap;
#include "../shared/field.glsl"
layout(binding = 5) uniform sampler2D starMap;
layout(binding = 6) uniform sampler2D earthMap;
layout(binding = 7) uniform sampler2D moonMap;
#include "../shared/camera.glsl"
#include "../shared/sky.glsl"

// Schedule storms in the moving cloud map, independent of the camera and
// panel. Stagger each cell so an update never lights the whole globe at once.
vec3 lightning(vec2 uv, float cloud, float sunlight) {
    // NOAA locations stay in geographic coordinates even when clouds drift.
    vec2 grid = observed > 0. ? vec2(120.,60.) : vec2(48.,24.);
    vec2 cell = floor(uv*grid);
    float latitude = abs(uv.y-.5);
    float temperate = 1.-smoothstep(.25,.41,latitude);
    if (hash(cell+13.7) >= stormCoverage || temperate == 0.) return vec3(0.);

    float period = (2.8+3.6*hash(cell+8.2))/flashFrequency;
    float cycle = stormTime/period+hash(cell+24.6);
    vec2 seed = cell + mod(floor(cycle),1024.)*vec2(3.17,7.53);
    float age = fract(cycle)*period - .45*period*hash(seed+2.1);
    if (age < 0. || age > .62) return vec3(0.);

    // The second pulse is weaker and slightly displaced. A fixed mip level
    // checks the storm centre consistently even across mixed-DPI displays.
    vec2 centre = .28+.44*vec2(hash(seed+6.5),hash(seed-4.1));
    vec2 origin = (cell+centre)/grid;
    float strength;
    if (observed > 0.) {
        strength = sqrt(textureLod(stormMap,origin,0.).r);
        // The cloud snapshot may predate the storm, particularly offline.
        cloud = max(cloud,.55*opacityCloud);
    } else {
        float density = textureLod(weather,origin,3.).r;
        strength = smoothstep(.25,.66,density)*temperate;
    }
    vec2 delta = fract(uv*grid)-centre;
    float edge = 1.-smoothstep(.19,.28,length(delta));
    if (edge*strength == 0.) return vec3(0.);
    // Break up the pool of light using small variations fixed to the cloud.
    vec2 detail = delta*14.+cell;
    delta += .075*(vec2(noise(detail),noise(detail+7.1))-.5);
    delta.x *= cos((uv.y-.5)*tau*.5);
    float echo = bell((age-.28-.09*hash(seed+5.9))/.085);
    delta += vec2(.035,-.024)*echo;
    float burst = bell((age-.105)/.078)+echo*(.25+.52*hash(seed-2.3));
    float distance2 = dot(delta,delta);
    vec3 glow = vec3(.32,.48,.92)*exp(-distance2*48.)
              + vec3(.94,1.,1.)*exp(-distance2*315.);
    return glow*edge*strength*burst*cloud*flashBrightness*mix(1.,.08,sunlight);
}

void main() {
    vec2 p = position();
    float radius = .5*diameter*min(1.,aspect);
    vec2 offset = p-(center-.5)*vec2(aspect,-1.);
    GlobeHit hit = intersectGlobe(offset,radius,tilt,heading,latitude);
    float r = hit.radius;
    float pixel = fwidth(p.y);
    float aa = max(1e-6,fwidth(r));
    vec3 sky = vec3(.008,.013,.029);
    if (r > 1.-aa) {
        if (skyMode == 1.) sky += earthSky(p,pixel);
    }

    bool front;
    sky = astronomicalSky(offset,hit,sky,front);
    float z = hit.facing;
    vec3 n = hit.normal;
    float a = radians(sunAngle), d = radians(declination);
    vec3 sun = vec3(sin(a)*cos(d),sin(d),cos(a)*cos(d));
    if (physicalLight > 0.) sun = solarDirection;
    float mu = physicalLight == 0. && sunMode == 0. ? 1. : dot(n,sun);
    float light = smoothstep(-twilight,twilight,mu);
    vec3 air = atmosphere*vec3(.13,.47,1.)*(.085+.915*light);
    if (!front)
        sky += air*(.45*exp(-max(0.,r-1.)*175.)+.09*exp(-max(0.,r-1.)*34.));

    vec2 uv,dx,dy;
    globeCoordinates(n,longitude,uv,dx,dy);
    if (!front && r < 1.+aa) {
        vec3 base = textureGrad(surface,uv,dx,dy).rgb;
        float cities = textureGrad(night,uv,dx,dy).r;
        vec2 cloudUV = vec2(fract(uv.x-drift),uv.y);
        float coverage = textureGrad(weather,cloudUV,dx,dy).r;
        float cloud = smoothstep(.09,.96,coverage)*opacityCloud;
        vec3 land = base*vec3(1.05,1.07,1.09)+vec3(.012,.05,.105);
        vec3 day = mix(land,vec3(1.),cloud)*(.46+.54*sqrt(max(0.,mu)));
        vec3 dark = land*vec3(.045,.067,.125)+cloud*vec3(.035,.06,.095);
        dark += cityLights*vec3(1.65,1.09,.49)*cities*(1.-.76*cloud);
        vec3 earth = mix(dark,day,light)+air*(.62*pow(1.-z,4.)+.09*(1.-z));
        if (flashBrightness > 0. && (cloud > 0. || observed > 0.))
            earth += lightning(observed > 0. ? uv : cloudUV,cloud,light);
        sky = mix(sky,earth,1.-smoothstep(1.-aa,1.+aa,r));
    }
    fragColor = vec4(sky,1.)*qt_Opacity;
}
