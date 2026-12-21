# StromaCount on Linux

[Run the public example in Colab](https://colab.research.google.com/github/mrtemroztrk/stroma-count/blob/main/examples/stromacount.ipynb) · [Download the Jupyter notebook](https://github.com/mrtemroztrk/stroma-count/raw/refs/heads/main/examples/stromacount.ipynb?download=1)

You will install [StromaCount](https://pypi.org/project/stromacount/) from PyPI, download a public pancreatic cancer H&E image and create **review.html**. Run each block in order in the same terminal. Stop if a command fails. You only need internet access for installation and the sample download.

## 1. Check Python

Open **Terminal** or connect to your server over SSH. Use your usual account. Check for CPython 3.10 or newer and curl.

```bash
python3 --version
curl --version
```

If either command is missing or creating the environment below fails with an `ensurepip` error, install the prerequisites for your distribution. On **Ubuntu or Debian**, run the following. Omit `sudo` if already logged in as root.

```bash
sudo apt update
sudo apt install python3 python3-venv curl
```

On **Fedora**, use `sudo dnf install python3 python3-pip curl`. If Python is older than 3.10, use a newer interpreter, for example `python3.12 -m venv .venv` in step 2. Leave the system Python in place.

## 2. Install StromaCount

Use a new folder for this example. The local `.venv` directory keeps this installation separate from the operating system. You can run its Python directly without activation.

```bash
mkdir -p ~/stromacount-demo
cd ~/stromacount-demo
python3 -m venv .venv
.venv/bin/python -m pip install stromacount
.venv/bin/python -c "import stromacount; from importlib.metadata import version; print(version('stromacount'))"
```

The last line prints the installed version. For the exact release used below, run `.venv/bin/python -m pip install "stromacount==0.6.2"`.

If you previously saw `externally-managed-environment`, use the `.venv/bin/python` commands above. Keep system package protection enabled.

## 3. Download a real PDAC section

[Peng et al.](https://doi.org/10.1016/j.xcrm.2026.102611) deposited this image as [GEO sample GSM9331990](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331990). The download is about 3.3 MiB. Leave the file compressed.

```bash
curl -fL --retry 2 -o ST11588.png.gz "https://www.ncbi.nlm.nih.gov/geo/download/?acc=GSM9331990&file=GSM9331990_ST11588_tissue_hires_image.png.gz&format=file"
```

If the download fails, use the GEO link above. Save `GSM9331990_ST11588_tissue_hires_image.png.gz` as `ST11588.png.gz` in the demo folder.

## 4. Create the report

Paste the entire block. It saves a short Python script and runs it. Repeating this step replaces `review.py` and `review.html` in the demo folder.

```bash
cat > review.py <<'PY'
from pathlib import Path
from stromacount import create_dots

# This scale applies only to the ST11588 high-resolution PNG from GEO.
report = create_dots("ST11588.png.gz", "review", mpp=3.1426)
print(Path(report).resolve())
PY
.venv/bin/python review.py
```

The terminal prints the full path to **review.html**. The report includes the image and works offline.

## 5. Open the report

On a Linux desktop, run the following command or double-click the file in your file manager. Skip this command on a remote server.

```bash
xdg-open review.html
```

**Using SSH or a phone?** Open the SFTP file browser for the same connection. Download only `review.html` from the path printed in step 4 and open it in a browser on your device. You do not need to expose a web server.

With **All candidates** selected, the 0.6.2 example has 501 green stroma candidates and 152 red tumor candidates. Toggle a layer, press **Space** to hide both, or select a dot to see its score. Hollow dots need review. These are research predictions on a development sample. They do not establish a diagnosis.

## 6. Use your own image

Copy an RGB TIFF named `section.tiff` into the demo folder. These commands also work after you reopen Terminal. The separate output name keeps the example report.

```bash
cd ~/stromacount-demo
.venv/bin/python -c "from stromacount import create_dots; print(create_dots('section.tiff', 'my-section'))"
xdg-open my-section.html
```

On a server, skip the last command and transfer `my-section.html` over SFTP. If the image lacks scale metadata, pass its known pixel size. For a 0.5 µm/pixel scan, use `create_dots("section.tiff", "my-section", mpp=0.5)`. The demo value `3.1426` belongs to ST11588. Check the embedded image for identifiers before sharing any report.

## Troubleshooting

- **No module named stromacount** — Return to the demo folder and repeat the last two commands in step 2.
- **File not found** — Run `ls -lh` and confirm that `review.py` and `ST11588.png.gz` are in this folder.
- **Certificate verification failed** — Check the system clock and your distribution’s CA certificates. Keep HTTPS verification enabled.
- **pip tries to compile the package** — Run `.venv/bin/python -m pip install --upgrade pip` and try the installation again. See [building from source](usage.md#building-from-source) if no matching wheel is available.

[Read the example results](usage.md#check-the-example-report) · [Supported formats and settings](usage.md#image-scale) · [Benchmark and citations](benchmark.md)
