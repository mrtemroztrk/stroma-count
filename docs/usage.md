# Using StromaCount

[Run the public example in Colab](https://colab.research.google.com/github/mrtemroztrk/stroma-count/blob/main/examples/stromacount.ipynb) · [Download the Jupyter notebook](https://github.com/mrtemroztrk/stroma-count/raw/refs/heads/main/examples/stromacount.ipynb?download=1)

## Choose your operating system

Start with [Linux](linux.md), [Windows](windows.md) or [macOS](macos.md). Each guide takes you from an empty folder to an interactive report using the same public H&E image. If you already have a virtual environment, you can install directly in it.

Install the package into the same Python environment that runs your scripts.

```sh
python -m pip install stromacount
```

The import name is `stromacount`. Use CPython 3.10 or later. A matching wheel lets pip install the extension without a compiler. If pip selects a source archive, see [Building from source](#building-from-source).

## Check the example report

The [example script](../examples/review.py) reads the compressed PNG directly. Open `review.html` in a browser. Use **All candidates** and enable both layers. On narrow screens, open the panel in the upper left.

1. Press **Space** to compare the unmarked tissue with the predictions. Zoom in and click a red or green dot. **Tumor margin** is the signed decision score. **Main contribution** names the measurement or baseline with the largest absolute contribution.
2. Choose **Needs review only** to see hollow dots. A small margin or a second set of rules can flag a dot for review without changing its color.
3. Return to **All candidates** before comparing the layers. The following counts come from StromaCount 0.6.2 with default spacing.

| Layer | Screened | Needs review | All candidates |
| --- | ---: | ---: | ---: |
| Stroma (green) | 350 | 151 | 501 |
| Tumor (red) | 53 | 99 | 152 |
| Total | 403 | 250 | 653 |

These are sampling points. They do not count cells or measure the percentage of the slide occupied by tumor. ST11588 contributed to model development. This example checks that the installation works. See the [benchmark](benchmark.md) for comparisons with pathology annotations.

### Where the image and scale come from

The [GEO record GSM9331990](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331990) lists this primary human PDAC specimen as sample 53, library ST11588, in [Peng et al.](https://doi.org/10.1016/j.xcrm.2026.102611). The example uses the 2,000 × 1,951 pixel H&E image `GSM9331990_ST11588_tissue_hires_image.png.gz`. If the terminal download fails, download that exact file under **Supplementary file** and save it in the demo folder as `ST11588.png.gz`.

The study used 55 µm spots. The [scale factors](https://www.ncbi.nlm.nih.gov/geo/download/?acc=GSM9331990&file=GSM9331990_ST11588_scalefactors_json.json.gz&format=file) put each spot at about 17.5 pixels in this PNG. Dividing 55 by that diameter gives approximately 3.1426 µm per pixel. Use the scale for your own image when switching samples.

## Review a pancreatic H&E image

```python
from pathlib import Path
from stromacount import create_dots

section = Path("pancreas.tiff")
output = create_dots(section, "review")
print(Path(output).resolve())
```

Open `review.html` in your browser. It includes the image and works offline. Running the same command again replaces the previous report. Use a different output name to keep both.

| Control | What it does |
| --- | --- |
| Stroma / Tumor | Toggle green and red markers independently. |
| Hide all | Inspect the underlying tissue. Press Space to toggle markers. |
| Screened only | Show filled markers that passed the review checks. |
| Needs review only | Show hollow markers with a small margin or conflicting evidence. |
| Selected point | Click a marker to inspect its score, strongest contribution and location. |

Scroll to zoom and drag to pan. Marker size and opacity affect only the display.

### Image scale

```python
create_dots("field.png", "field-review", mpp=0.5, spacing=32)
```

- `mpp` is micrometers per source pixel. Use the actual scanner value when known. The package reads supported scale metadata when available. For TIFF, specify the scale of the full-resolution first page.
- `spacing` sets the distance in pixels between neighboring centers in the analysis image. Decrease it for a denser grid. The default spacing is about 100 µm when the scale is known.
- `level` selects a TIFF directory by its zero-based index. Omit it for automatic selection.

The default sampling diameter is about 55 µm, or 18 pixels if the scale is unknown. Color, local contrast, tissue alignment and bright spaces contribute to the score. A positive margin favors tumor. A zero or negative margin favors stroma. Its magnitude is not a calibrated probability.

Start with a cropped RGB field if your slide will not open. The reader supports RGB TIFF and BigTIFF, some JPEG-tiled SVS files, color PNG and JPEG, uncompressed BMP, and binary PPM. JPEG 2000 and proprietary slide formats may require conversion. Individual images or TIFF tiles are limited to 64 million pixels. For very large sections, choose a suitable pyramid level or crop.

## Measure an annotated mask

Use a rectangular grid of integer labels, byte rows, or a two-dimensional unsigned-byte buffer. Set the label values explicitly if they differ from the defaults.

```python
from stromacount import analyze, tumor_roi

mask = [
    [0, 7, 7, 0],
    [3, 3, 3, 9],
    [3, 0, 0, 0],
]
labels = dict(tumor=7, stroma=3, background=0, exclude=[9])

whole = analyze(mask, **labels)
print(whole["tumor_pixels"], whole["stroma_pixels"])  # 2 4

roi = tumor_roi(mask, radius_px=1, tumor=7)
local = analyze(mask, roi=roi, **labels)
print(local["stroma_pixels"])  # 2
print(local["stroma_percentage"])  # 50.0
```

The region includes tumor centers and all pixel centers within the specified Euclidean distance. The denominator for both percentages is tumor pixels plus stroma pixels. If neither occurs, both percentages are `None`. Unexpected labels raise a `ValueError`.

## Interpretation

Image dots are sampling predictions. Use a labeled mask for pixel area measurements. Normal pancreas, ducts and inflammation can be mistaken for tumor, especially outside regions selected for tumor and stroma. Screening can remove true tumor points. Review the entire image and keep the fraction of retained points with any filtered result. For exploratory research only.

The rules were developed with pancreatic H&E material from [Peng et al.](https://pmc.ncbi.nlm.nih.gov/articles/PMC12923980/), [Moncada et al.](https://doi.org/10.1038/s41587-019-0392-8) and [Kim et al.](https://doi.org/10.3389/fonc.2024.1346237). The studies use different labels. Results on these data do not establish performance on new patients.

See the [open-data benchmark and citations](benchmark.md) for data accessions, the original annotation sources, exact denominators and a way to recheck the summary metrics.

## Building from source

From the repository root, run the following commands in a clean Python environment.

```sh
python -m pip install .
python -m unittest discover -s tests -v
```

Use a C11 compiler and the development headers for your Python installation. On Windows, install Visual Studio Build Tools with **Desktop development with C++**. On macOS, use the Xcode Command Line Tools. On Linux, install your distribution's C build tools and Python development package.

The viewer is embedded in the extension. After editing `focus/view.html`, regenerate the header with `python tools_embed_view.py` before rebuilding.
