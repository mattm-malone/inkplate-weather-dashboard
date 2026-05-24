import os
import argparse
from PIL import Image

# Inkplate 6COLOR palette (RGB values)
INKPLATE_COLORS = {
    0: (0, 0, 0),       # Black
    1: (255, 255, 255), # White
    2: (0, 255, 0),     # Green
    3: (0, 0, 255),     # Blue
    4: (255, 0, 0),     # Red
    5: (255, 255, 0),   # Yellow
    6: (255, 128, 0),   # Orange
}

def rgb_to_inkplate_color(rgb):
    """Convert RGB color to nearest Inkplate 6COLOR palette color"""
    min_distance = float('inf')
    closest_color = 0
    
    for color_index, palette_rgb in INKPLATE_COLORS.items():
        distance = sum((rgb[i] - palette_rgb[i]) ** 2 for i in range(3)) ** 0.5
        if distance < min_distance:
            min_distance = distance
            closest_color = color_index
    
    return closest_color

def pack_pixels_inkplate(pixel_array, width):
    """Pack Inkplate pixels (4 bits per pixel, 2 per byte)"""
    packed = []
    last = 0

    for i in range(len(pixel_array)):
        val = (pixel_array[i] & 0x07) << 5  # 3-bit index shifted left 5

        if (i % width) % 2 == 0:  # even column
            last = val & 0xF0
        else:  # odd column
            last |= (val >> 4) & 0x0F
            packed.append(last)
            last = 0

    if width % 2 != 0:  # handle odd-width case
        packed.append(last)

    return packed

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--size", type=int, default=150, help="Resize images to this square size")
    parser.add_argument("--postfix", type=str, default="", help="Postfix to add to file name and const name")
    parser.add_argument("--indir", type=str, default="./icons", help="Input directory with images")
    parser.add_argument("--outdir", type=str, default="./binary_Icons", help="Output directory for .h files")
    args = parser.parse_args()

    size = args.size
    postfix = args.postfix
    indir = args.indir
    outdir = args.outdir

    if not os.path.exists(outdir):
        os.makedirs(outdir)

    for file in os.listdir(indir):
        if file == ".DS_Store":
            continue

        in_path = os.path.join(indir, file)
        print(f"Processing {file}...")

        im = Image.open(in_path)
        im = im.resize((size, size), Image.Resampling.NEAREST)

        if im.mode in ('RGBA', 'LA') or 'transparency' in im.info:
            background = Image.new('RGB', im.size, (255, 255, 255))
            if im.mode == 'P' and 'transparency' in im.info:
                im = im.convert('RGBA')
            background.paste(im, mask=im.split()[-1] if im.mode in ('RGBA', 'LA') else None)
            im = background
        elif im.mode != 'RGB':
            im = im.convert('RGB')

        pixels = []
        for y in range(size):
            for x in range(size):
                rgb = im.getpixel((x, y))[:3]
                color_index = rgb_to_inkplate_color(rgb)
                pixels.append(color_index)

        packed_data = pack_pixels_inkplate(pixels, size)

        base_name = os.path.splitext(file)[0]
        out_name = f"icon_{base_name}{postfix}"
        header_path = os.path.join(outdir, f"{out_name}.h")

        with open(header_path, "w") as f:
            print(f"const uint8_t {out_name}[] PROGMEM = {{", file=f)
            print(",".join([hex(b) for b in packed_data]), file=f)
            print("};", file=f)

        print(f"Converted {file} -> {out_name}.h")

    print("Conversion complete!")
