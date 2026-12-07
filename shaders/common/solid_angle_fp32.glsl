// Unit directions and signed solid angles, using the same FP32 formula as the
// brute-force shader. Kept separate from its FP64 reference implementation.
float invalid_angle() { return uintBitsToFloat(0x7fc00000u); }
vec3 unit_direction(vec3 value, inout bool valid) {
    float scale=max(max(abs(value.x),abs(value.y)),abs(value.z));
    if (scale==0 || isnan(scale) || isinf(scale)) { valid=false; return vec3(0); }
    vec3 scaled=value/scale;
    return scaled/sqrt(dot(scaled,scaled));
}
float solid_angle_directions(vec3 a, vec3 b, vec3 c) {
    const float pi=3.14159265358979323846;
    float numerator=dot(a,cross(b,c));
    float denominator=1+dot(a,b)+dot(b,c)+dot(c,a);
    if (numerator==0) return denominator<=0 ? invalid_angle() : 0;
    if (denominator==0) return numerator<0 ? -pi : pi;
    return 2*atan(numerator,denominator);
}
