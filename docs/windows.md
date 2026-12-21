# StromaCount on Windows

[Run the public example in Colab](https://colab.research.google.com/github/mrtemroztrk/stroma-count/blob/main/examples/stromacount.ipynb) · [Download the Jupyter notebook](https://github.com/mrtemroztrk/stroma-count/raw/refs/heads/main/examples/stromacount.ipynb?download=1)

You will install [StromaCount](https://pypi.org/project/stromacount/) from PyPI, download a public pancreatic cancer H&E image and create **review.html**. Run each block in order in the same terminal. Stop if a command fails. You only need internet access for installation and the sample download.

## 1. Check Python

Open **Windows Terminal** and choose **PowerShell**. Run these commands at the PowerShell prompt. If you see `>>>`, type `exit()` first.

```powershell
py -3 --version
```

Use standard 64-bit CPython 3.10 or newer on x64, or 3.11 or newer on Windows ARM64 for a prebuilt wheel. If `py` is unavailable, try `python --version`. If that works, use `python -m venv .venv` in step 2.

If you need Python, install the [Python install manager](https://www.python.org/downloads/windows/), reopen PowerShell and run `pymanager install 3.13`. Then check `py -3 --version` again.

## 2. Install StromaCount

Use a new folder for this example. Calling the Python executable in `.venv` directly avoids PowerShell activation and execution policy changes.

```powershell
New-Item -ItemType Directory -Force -Path "$HOME\stromacount-demo" | Out-Null
Set-Location "$HOME\stromacount-demo"
py -3 -m venv .venv
.\.venv\Scripts\python.exe -m pip install stromacount
.\.venv\Scripts\python.exe -c "import stromacount; from importlib.metadata import version; print(version('stromacount'))"
```

The last line prints the installed version. For the exact release used below, run `.\.venv\Scripts\python.exe -m pip install "stromacount==0.6.2"`.

## 3. Download a real PDAC section

[Peng et al.](https://doi.org/10.1016/j.xcrm.2026.102611) deposited this image as [GEO sample GSM9331990](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331990). The download is about 3.3 MiB. Leave the file compressed.

```powershell
curl.exe -fL --retry 2 -o ST11588.png.gz "https://www.ncbi.nlm.nih.gov/geo/download/?acc=GSM9331990&file=GSM9331990_ST11588_tissue_hires_image.png.gz&format=file"
```

If the download fails, use the GEO link above. Save `GSM9331990_ST11588_tissue_hires_image.png.gz` as `ST11588.png.gz` in the demo folder.

## 4. Create the report

Paste the entire block. It saves a short Python script and runs it. Repeating this step replaces `review.py` and `review.html` in the demo folder.

```powershell
@'
from pathlib import Path
from stromacount import create_dots

# This scale applies only to the ST11588 high-resolution PNG from GEO.
report = create_dots("ST11588.png.gz", "review", mpp=3.1426)
print(Path(report).resolve())
'@ | Set-Content -Encoding ascii review.py
.\.venv\Scripts\python.exe review.py
```

The terminal prints the full path to **review.html**. The report includes the image and works offline.

## 5. Open the report

Run this command to open the report in your default browser.

```powershell
Start-Process .\review.html
```

With **All candidates** selected, the 0.6.2 example has 501 green stroma candidates and 152 red tumor candidates. Toggle a layer, press **Space** to hide both, or select a dot to see its score. Hollow dots need review. These are research predictions on a development sample. They do not establish a diagnosis.

## 6. Use your own image

Copy an RGB TIFF named `section.tiff` into the demo folder. These commands also work after you reopen PowerShell. The separate output name keeps the example report.

```powershell
Set-Location "$HOME\stromacount-demo"
.\.venv\Scripts\python.exe -c "from stromacount import create_dots; print(create_dots('section.tiff', 'my-section'))"
Start-Process .\my-section.html
```

If the image lacks scale metadata, pass its known pixel size. For a 0.5 µm/pixel scan, use `create_dots("section.tiff", "my-section", mpp=0.5)`. The demo value `3.1426` belongs to ST11588. Check the embedded image for identifiers before sharing any report.

## Troubleshooting

- **No module named stromacount** — Return to the demo folder and repeat the last two commands in step 2.
- **File not found** — Run `Get-ChildItem` and confirm that `review.py` and `ST11588.png.gz` are in this folder.
- **curl.exe is unavailable** — Use the manual download in step 3.
- **pip tries to compile the package** — Run `.\.venv\Scripts\python.exe -m pip install --upgrade pip` and try the installation again. See [building from source](usage.md#building-from-source) if no matching wheel is available.

[Read the example results](usage.md#check-the-example-report) · [Supported formats and settings](usage.md#image-scale) · [Benchmark and citations](benchmark.md)
