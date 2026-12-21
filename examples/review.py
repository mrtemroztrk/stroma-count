from pathlib import Path
from stromacount import create_dots

# This scale applies only to the ST11588 high-resolution PNG from GEO.
report = create_dots("ST11588.png.gz", "review", mpp=3.1426)
print(Path(report).resolve())
