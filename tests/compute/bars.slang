// Count values in [0, output_count); ignore values outside this range.
// user.x is the full-height count. Heights are rounded down and clamped.
uint2 compute_item(uint value, uint index, ComputeParams p) {
    return uint2(value, 1);
}

float4 display_bin(uint bin, uint value, uint2 pixel, ComputeParams p) {
    float ratio = saturate(float(value) / float(max(p.user.x, 1u)));
    uint rows = uint(ratio * float(p.height));
    return pixel.y >= p.height - rows ? float4(0, 1, 0, 1) : float4(0, 0, 0, 1);
}
