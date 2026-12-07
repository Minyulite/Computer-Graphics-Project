// Shared guard for the paper correction and retry variant. This segment only
// requests direct evaluation; it never displaces the actual winding query.
bool nearby_crossing(accelerationStructureEXT acceleration,vec3 query,vec3 direction,float proximity) {
    float step=proximity/length(direction);
    if (step<=0) return false;
    vec3 origin=query-step*direction;
    if (any(isinf(origin)) || any(isnan(origin))) return true;
    rayQueryEXT guard_ray;
    rayQueryInitializeEXT(guard_ray,acceleration,gl_RayFlagsNoOpaqueEXT,0xff,origin,0,direction,2*step);
    while (rayQueryProceedEXT(guard_ray)) { rayQueryTerminateEXT(guard_ray); return true; }
    return false;
}
