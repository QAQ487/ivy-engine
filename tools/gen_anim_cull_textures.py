#!/usr/bin/env python3
"""Generate the animation culling debug view textures (needs Pillow).

Drawn 4x larger and scaled down for smooth edges. Sizes must match
src/app/rendering/anim_cull_view.cpp.
"""
import os

from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                   "resources", "texture", "anim_cull")
S = 4  # supersampling


def canvas(w, h):
    im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def save(im, name, w, h):
    im.resize((w, h), Image.LANCZOS).save(os.path.join(OUT, name))


def box(*v):
    return [c * S for c in v]


def camera():
    """Camera glyph seen from above, lens pointing up."""
    im, d = canvas(40, 40)
    white, ink = (245, 248, 255, 255), (20, 30, 50, 255)
    d.polygon(box(12, 6, 28, 6, 24, 17, 16, 17), fill=(255, 210, 60, 255), outline=ink)
    d.rounded_rectangle(box(9, 16, 31, 34), 4 * S, fill=white, outline=ink, width=2 * S)
    d.ellipse(box(16, 21, 24, 29), fill=ink)
    save(im, "camera.png", 40, 40)


def edge():
    """One field-of-view edge, stretched and rotated between two projected points."""
    im, d = canvas(64, 8)
    d.rectangle(box(0, 2, 63, 5), fill=(255, 225, 100, 235))
    save(im, "edge.png", 64, 8)


def legend():
    """Backing panel for the counters and colour key under the top camera."""
    w, h = 560, 162
    im, d = canvas(w, h)
    d.rounded_rectangle(box(1, 1, w - 2, h - 2), 10 * S, fill=(14, 20, 32, 225),
                        outline=(110, 190, 255, 255), width=2 * S)
    d.line(box(10, 106, w - 10, 106), fill=(110, 190, 255, 110), width=S)
    save(im, "legend.png", w, h)


def pip_frame():
    w, h = 560, 420
    im, d = canvas(w, h)
    d.rectangle(box(0, 0, w - 1, h - 1), outline=(14, 20, 32, 255), width=6 * S)
    d.rectangle(box(2, 2, w - 3, h - 3), outline=(110, 190, 255, 255), width=2 * S)
    d.rounded_rectangle(box(8, 8, 190, 36), 6 * S, fill=(14, 20, 32, 215))
    d.ellipse(box(16, 16, 28, 28), fill=(255, 70, 70, 255))  # "live" dot
    save(im, "pip_frame.png", w, h)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for make in (camera, edge, legend, pip_frame):
        make()
    print("wrote", os.path.normpath(OUT))
