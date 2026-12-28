"""Check the authorized B-only, 25% single-slider scene, never an editor."""
from preview_client import coordinates


def sample_slider(reply):
    f = reply.fields
    vw, vh = coordinates(f['viewport'], 2)
    x, y, w, h = coordinates(f['demo/slider'], 4)
    if (f['children'] != 'demo/slider:slider' or f['percent'] != '25' or f['focused'] != '0'
            or (x, y, w, h) != (vw/2 - 64, vh/2 + 28, 128, 24)
            or coordinates(f['demo/controls'], 4) != (x, y, w, h)):
        raise ValueError('Wrong dynamic slider layout')

    def encode(channel):
        # rgb() supplies linear channel / 255. The transfer applies to RGB only.
        if f['encoding'] == 'linear':
            return channel
        value = channel / 255
        return round(255 * (12.92 * value if value <= .0031308 else 1.055 * value ** (1 / 2.4) - .055))

    width, height = int(f['width']), int(f['height'])
    pixels = []
    # Old 200-wide track (now background), fill, thumb, unfilled track.
    for dx, color in [(-16, (20, 26, 40)), (16, (102, 217, 196)), (32, (237, 242, 255)), (96, (62, 77, 99))]:
        u, v = int((x + dx) * width / vw), int((y + h/2) * height / vh)
        if not (0 <= u < width and 0 <= v < height):
            raise ValueError('Slider sample outside viewport')
        offset = 4 * (v * width + u)
        rgba = reply.pixels[offset:offset+4]
        expected = (*map(encode, color), 255)
        if len(rgba) != 4 or any(abs(a-b) > 2 for a, b in zip(rgba, expected)):
            raise ValueError('Wrong dynamic slider pixels')
        pixels.append(list(rgba))
    return dict(window='b', frame=int(f['frame']), revision=int(f['revision']), encoding=f['encoding'],
                size=[width, height], rgba=pixels)
