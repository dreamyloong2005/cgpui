"""Two real mcpp object shapes, independent of the production policy."""
RENDERER = 'cgpui_renderer'
LEAF = 'cgpui_image-codec'


def codec_inputs(suffix, owner=RENDERER):
    package_id = '7a3a46e6' if owner == RENDERER else 'd18519f9'
    return [f'obj/{owner}/{package_id}/__ws/src/renderer/{stem}.{suffix}'
            for stem in ('image_decode_stb', 'image_format_detection')]
