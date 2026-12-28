"""Regenerate tests/jpx-tiny.pdf: one page holding one small JPEG 2000
(JPXDecode) image. MSYS2's GCC-built QtPdf corrupts the heap decoding any
JPEG 2000 image, so tests/pdfsmoke renders this to check a QtPdf build.

    pip install pymupdf pillow
    python tests/make-jpx-fixture.py tests/jpx-tiny.pdf
"""
import io
import sys

import pymupdf
from PIL import Image, ImageDraw

im = Image.new("L", (64, 64), 255)
d = ImageDraw.Draw(im)
d.rectangle([8, 8, 40, 40], fill=0)
d.ellipse([24, 24, 60, 60], fill=128)
buf = io.BytesIO()
im.save(buf, "JPEG2000")

doc = pymupdf.open()
page = doc.new_page(width=200, height=200)
page.insert_image(pymupdf.Rect(20, 20, 180, 180), stream=buf.getvalue())
doc.set_metadata({"title": "yapr JPEG 2000 test", "producer": "yapr tests"})
doc.save(sys.argv[1], garbage=4, deflate=True)
