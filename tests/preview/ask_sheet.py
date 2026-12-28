"""Join the ask_preview PPM frames into one PNG contact sheet: ask_sheet.py <ppm-prefix> <out.png>.

Frames are the real 368x448 renderer output; the sheet labels them and draws the Home band (y >= 420) and the
rounded safe area outline as thin guides on a copy, never on the frames themselves."""
import glob
import sys

from PIL import Image, ImageDraw

W, H, PAD, LABEL = 368, 448, 16, 26


def main(prefix, out):
    files = sorted(glob.glob(prefix + "-*.ppm"))
    if not files:
        raise SystemExit("no frames for " + prefix)
    cols = 5
    rows = (len(files) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * (W + PAD) + PAD, rows * (H + PAD + LABEL) + PAD), (40, 40, 44))
    draw = ImageDraw.Draw(sheet)
    for i, path in enumerate(files):
        x, y = PAD + (i % cols) * (W + PAD), PAD + (i // cols) * (H + PAD + LABEL)
        frame = Image.open(path).convert("RGB")
        guide = frame.copy()
        g = ImageDraw.Draw(guide)
        g.line([(0, 420), (W, 420)], fill=(255, 0, 255), width=1)
        sheet.paste(guide, (x, y + LABEL))
        draw.text((x, y + 6), path[len(prefix) + 1:-4], fill=(235, 235, 235))
    sheet.save(out)
    print(out, sheet.size, len(files), "frames")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
