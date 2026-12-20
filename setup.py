"""Build the C extension with the stable buffer API on CPython 3.11+."""
import sys
import sysconfig
from setuptools import Extension, setup

stable = sys.version_info >= (3,11) and not sysconfig.get_config_var("Py_GIL_DISABLED")
windows = sys.platform == "win32"
module = Extension(
    "stromacount",
    sources=["stromacount.c", "focus/api.c", "focus/model.c", "focus/output.c",
             "dots/read.c", "dots/png.c", "dots/jpeg.c", "dots/tiff.c",
             "dots/deflate.c", "dots/context.c", "dots/classify.c", "descriptor.c"],
    include_dirs=[".", "focus", "dots"],
    libraries=[] if windows else ["m"],
    py_limited_api=stable,
    define_macros=[("Py_LIMITED_API", "0x030B0000")] if stable else [],
    extra_compile_args=["/std:c11", "/O2", "/utf-8"] if windows else
                       ["-std=c11", "-O3", "-fvisibility=hidden", "-ffunction-sections", "-g0"],
    extra_link_args=["-Wl,--gc-sections"] if sys.platform.startswith("linux") else [],
)
setup(ext_modules=[module], options={"bdist_wheel":{"py_limited_api":"cp311"}} if stable else {})
