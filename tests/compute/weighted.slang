uint2 compute_item(uint value, uint index, ComputeParams p) {
    return uint2((value ^ index) % p.output_count, value * p.user.x + p.user.y);
}

float4 display_bin(uint bin, uint value, uint2 pixel, ComputeParams p) {
    float bit = float((value >> (pixel.y & 31)) & 1);
    return float4(bit, bit, bit, 1);
}
