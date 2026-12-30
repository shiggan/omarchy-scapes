// The view pivots about the selected point on a unit sphere. A zero tilt
// gives the original orthographic framing. At higher tilts the eye moves
// closer and the rays diverge. Keep the focal scale in sync with zoom().
struct GlobeHit {
    vec3 normal;
    vec3 eye;
    float radius;
    float facing;
    float depth;
};

vec3 toMeridian(vec3 v, vec2 pitch, vec2 bearing, vec2 lat) {
    v.yz = mat2(pitch.y,pitch.x,-pitch.x,pitch.y)*v.yz;
    v.xy = mat2(bearing.y,bearing.x,-bearing.x,bearing.y)*v.xy;
    v.yz = mat2(lat.y,-lat.x,lat.x,lat.y)*v.yz;
    return v;
}

vec2 rotation(float degrees) {
    float a = radians(degrees);
    return vec2(sin(a),cos(a));
}

GlobeHit intersectGlobe(vec2 offset, float scale, float tilt, float heading, float latitude) {
    vec2 pitch = rotation(tilt);
    vec2 bearing = rotation(heading);
    vec2 lat = rotation(latitude);
    vec3 ray = normalize(vec3(offset*pitch.x/1.5,-1.));
    vec3 plane = vec3(offset/scale,0.) + vec3(0.,pitch);
    if (orbitDistance > 0.) {
        ray = normalize(vec3(offset,-focal));
        plane = vec3(0.,pitch)*orbitDistance;
    }
    float along = -dot(plane,ray);
    vec3 closest = plane - ray*dot(plane,ray);
    float distanceToAxis = orbitDistance > 0. && along < 0. ? orbitDistance : length(closest);
    float facing = sqrt(max(0.,1.-dot(closest,closest)));
    vec3 normal = closest-ray*facing;
    return GlobeHit(toMeridian(normal,pitch,bearing,lat),
                    toMeridian(-ray,pitch,bearing,lat),distanceToAxis,facing,
                    orbitDistance > 0. ? along-facing : 1./scale);
}

// Unwrap derivatives before sampling so the date line stays sharp.
void globeCoordinates(vec3 n, float longitude, out vec2 uv, out vec2 dx, out vec2 dy) {
    uv = vec2(.5+longitude/360.+atan(n.x,n.z)/tau, .5-asin(clamp(n.y,-1.,1.))*2./tau);
    dx = dFdx(uv);
    dy = dFdy(uv);
    dx.x -= round(dx.x);
    dy.x -= round(dy.x);
    uv.x = fract(uv.x);
}
