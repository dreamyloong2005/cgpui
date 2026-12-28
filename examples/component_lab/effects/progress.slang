// Slot 0: fraction. Slots 1 and 2: unpremultiplied fill and track colors.
float4 effect(EffectInput input, EffectParams params) {
    return input.uv.x < saturate(params.v[0].x) ? params.v[1] : params.v[2];
}
