# StromaCount

StromaCount is a small C extension for Python that helps researchers inspect **tumor and stroma candidates** in pancreatic H&E sections. It can also count pixels in an existing segmentation mask. It runs locally and has no third-party runtime dependencies.

## Try a real PDAC section

**[Open in Google Colab](https://colab.research.google.com/github/mrtemroztrk/stroma-count/blob/main/examples/stromacount.ipynb)** · [Download the notebook](https://github.com/mrtemroztrk/stroma-count/raw/refs/heads/main/examples/stromacount.ipynb?download=1) · [Preview on GitHub](https://github.com/mrtemroztrk/stroma-count/blob/main/examples/stromacount.ipynb)

1. In Colab, choose **Runtime → Run all**. In Jupyter, open the downloaded notebook in a fresh Python kernel and select **Run All**. A CPU is enough.
2. The notebook installs StromaCount, downloads the [ST11588 pancreatic H&E image from NCBI GEO](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331990), verifies the file and generates **review.html**.
3. Open the downloaded HTML in a browser. In Jupyter, use the link in the last cell or download the file from `stromacount-demo`. Select a dot to see its score or press **Space** to compare the tissue with and without markers.

With the default settings, this example yields 501 green stroma candidates and 152 red tumor candidates. The 653 dots are predictions on a development sample. [Read the result breakdown](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/usage.md#check-the-example-report) before interpreting them.

## Run it on your computer

Each guide starts with the Python version check, creates a virtual environment and walks through the same example and your own image. Use CPython 3.10 or newer.

| Installation guide | Terminal | What it covers |
| --- | --- | --- |
| [Linux](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/linux.md) | Bash | Debian, Ubuntu, Fedora, SSH and phone access |
| [Windows](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/windows.md) | PowerShell | Installation without changing the execution policy |
| [macOS](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/macos.md) | Terminal | Apple silicon, Intel and Python certificates |

You can also [download the notebook and all guides together from PyPI](https://files.pythonhosted.org/packages/source/s/stromacount/stromacount-0.6.2.tar.gz). Extract the archive and open `examples/stromacount.ipynb` or the files in `docs/`. To use Colab with a local copy, choose **File → Upload notebook**.

If you already have a Python environment, install with pip.

```bash
python -m pip install stromacount
```

## Inspect a section

```python
from stromacount import create_dots

report = create_dots("section.tiff", "review")
print(report)  # review.html
```

Open **review.html** in a browser. Green dots mark stroma candidates and red dots mark tumor candidates. Toggle each layer in the left panel, zoom in, or click a dot to see what influenced the prediction. Hollow dots need closer review.

The report works offline and contains a copy of the image. Keep sensitive images in an approved local environment and check for identifying information before sharing a report.

Use an RGB TIFF, BigTIFF, PNG, JPEG, BMP or PPM file. Some pyramidal SVS files are supported. If the image lacks scale metadata, supply the known micrometers per pixel, for example `create_dots("section.png", "review", mpp=0.5)`.

## How it works

StromaCount samples small circles on a grid, skips blank areas and compares color, texture and light spaces with nearby tissue. Simple threshold rules combine those measurements into a score for each dot. A second check flags uncertain calls for review.

The score is not a probability. The two-class model can mistake normal pancreas and inflammation for tumor. Use it for exploratory research in regions already selected for tumor and stroma. It has not been validated for clinical diagnosis.

## Count an existing mask

If you already have labeled pixels, use `analyze` to measure areas directly. By default, 0 means background, 1 means tumor and 2 means stroma.

```python
from stromacount import analyze, tumor_roi

mask = [[0, 1, 1],
        [2, 2, 2]]

print(analyze(mask)["stroma_percentage"])  # 60.0
region = tumor_roi(mask, radius_px=1)
print(analyze(mask, roi=region)["stroma_pixels"])  # 2
```

The percentage uses only tumor and stroma pixels. The optional region includes tumor pixels and their surroundings within the specified radius.

## Open-data benchmark

In a seven-section comparison using [Peng et al.](https://doi.org/10.1016/j.xcrm.2026.102611) and [GEO GSE311783](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSE311783), 4,555 of 5,401 tumor or stroma spots agreed with the digitized pathologist labels (84.34%). Including other tissue types reduced tumor precision to 36.13%. These are development results.

[Kim et al.](https://doi.org/10.3389/fonc.2024.1346237) and [Moncada et al.](https://doi.org/10.1038/s41587-019-0392-8) provided separate regional comparisons. See the [benchmark methods, original datasets and citations](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/benchmark.md) for the selection criteria, exclusions and per-study results. The source distribution also includes the guide, aggregate counts and recalculation script.

[Usage guide and build instructions](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/usage.md)
