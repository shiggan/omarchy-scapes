// Isotropic coordinates in canvas heights. Positive y points up.
vec2 position() {
    vec2 uv = qt_TexCoord0;
    if (turn == 90.) uv = vec2(1.-uv.y, uv.x);
    if (turn == 180.) uv = 1.-uv;
    if (turn == 270.) uv = vec2(uv.y, 1.-uv.x);
    return (viewport.xy + uv*viewport.zw - .5)*vec2(aspect,-1.);
}
const float tau = 6.28318530718;
float hash(vec2 p) {
    vec3 q = fract(p.xyx * vec3(.1031,.1030,.0973));
    q += dot(q,q.yzx + 33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
float fbm(vec2 p) {
    float v = 0., a = .52;
    for(int i=0;i<5;++i) {
        v += a*noise(p);
        p = mat2(1.6,1.23,-1.23,1.6)*p + 3.7;
        a *= .49;
    }
    return v;
}
float bell(float x) { return exp(-x*x); }
