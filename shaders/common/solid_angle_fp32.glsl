// FP32 cone solid angles. The boundary triangles can have almost antipodal
// vertices, where the direct 1+a.b+b.c+c.a denominator loses significant bits.
float invalid_angle() { return uintBitsToFloat(0x7fc00000u); }
vec3 scaled_direction(vec3 value, inout bool valid) {
    float scale=max(max(abs(value.x),abs(value.y)),abs(value.z));
    if (scale==0 || isnan(scale) || isinf(scale)) { valid=false; return vec3(0); }
    return value/scale;
}

// Recover the product's rounding residual before subtracting. In particular,
// keep nearly parallel ray/endpoint cross products accurate in FP32.
float difference_of_products(float a,float b,float c,float d) {
    precise float product=c*d;
    precise float residual=fma(-c,d,product);
    precise float difference=fma(a,b,-product);
    return difference+residual;
}
vec3 accurate_cross(vec3 a,vec3 b) {
    return vec3(difference_of_products(a.y,b.z,a.z,b.y),
                difference_of_products(a.z,b.x,a.x,b.z),
                difference_of_products(a.x,b.y,a.y,b.x));
}
bool before(vec3 a,vec3 b) {
    return a.x!=b.x ? a.x<b.x : a.y!=b.y ? a.y<b.y : a.z<b.z;
}

float cone_solid_angle(vec3 a,float length_a,vec3 b,vec3 c) {
    const float pi=3.14159265358979323846;
    // Use identical arithmetic for both orientations of a geometric edge.
    // This changes no connectivity and still evaluates every boundary record.
    float orientation=1;
    if (before(c,b)) { vec3 swap=b; b=c; c=swap; orientation=-1; }
    bool valid=true;
    b=scaled_direction(b,valid); c=scaled_direction(c,valid);
    if (!valid) return invalid_angle();
    vec3 ab=accurate_cross(a,b), ac=accurate_cross(a,c);
    float nb=length(b), nc=length(c), db=dot(a,b), dc=dot(a,c);
    // |a||b|+a.b = |a x b|^2/(|a||b|-a.b) when a.b<0.
    // The rationalized form avoids subtracting almost equal lengths.
    float plus_b=db<0 ? dot(ab,ab)/(length_a*nb-db) : length_a*nb+db;
    float plus_c=dc<0 ? dot(ac,ac)/(length_a*nc-dc) : length_a*nc+dc;
    // Both arguments equal |a| times the unnormalized Van Oosterom formula:
    // D=(|a||b|+a.b)(|a||c|+a.c)+(a x b).(a x c)
    // N=a.((a x b) x (a x c))/|a|.
    precise float denominator=plus_b*plus_c+dot(ab,ac);
    float numerator=dot(a,accurate_cross(ab,ac))/length_a;
    if (numerator==0) return denominator<=0 ? invalid_angle() : 0;
    if (denominator==0) return orientation*(numerator<0 ? -pi : pi);
    return orientation*2*atan(numerator,denominator);
}

// Shared direct/patch surface evaluation for both robustness methods.
float triangle_solid_angle(vec3 vertex_a,vec3 vertex_b,vec3 vertex_c,vec3 query) {
    bool valid=true;
    vec3 a=scaled_direction(vertex_a-query,valid);
    return valid ? cone_solid_angle(a,length(a),vertex_b-query,vertex_c-query) : invalid_angle();
}
