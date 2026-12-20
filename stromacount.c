#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <limits.h>
#include <stdint.h>
static Py_ssize_t sc_size(PyObject *v) {
    return PyList_Check(v) ? PyList_Size(v) : PyTuple_Size(v);
}
static PyObject *sc_item(PyObject *v, Py_ssize_t i) {
    return PyList_Check(v) ? PyList_GetItem(v,i) : PyTuple_GetItem(v,i);
}
#include <string.h>

// Each label is an integer in [0, 255].
typedef struct {
    unsigned char allowed[256];
    Py_ssize_t bins[256];
    Py_ssize_t total;
} Counter;

static int add_label(Counter *c, PyObject *obj, int fallback)
{
    if (obj && !PyLong_CheckExact(obj)) {
        PyErr_SetString(PyExc_TypeError, "labels must be integers");
        return -1;
    }
    long id = obj ? PyLong_AsLong(obj) : fallback;
    if (id < 0 || id > 255) {
        PyErr_SetString(PyExc_ValueError, "labels must be in 0..255");
        return -1;
    }
    if (c->allowed[id]) {
        PyErr_Format(PyExc_ValueError, "label %ld assigned more than once", id);
        return -1;
    }
    c->allowed[id] = 1;
    return (int)id;
}

// Count a uniform block in one step.

static void count_bytes(Counter *c, const unsigned char *p, Py_ssize_t n)
{
    enum { BLOCK = 16 };
    Py_ssize_t x = 0;
    for (; x <= n - BLOCK; x += BLOCK) {
        // Compare adjacent bytes to detect uniform blocks.
        if (memcmp(p + x, p + x + 1, BLOCK - 1) == 0) {
            c->bins[p[x]] += BLOCK;
        } else {
            for (int j = 0; j < BLOCK; j++)
                c->bins[p[x + j]]++;
        }
    }
    for (; x < n; x++)
        c->bins[p[x]]++;
}

#include "roi.h"

static int count_grid(Counter *c, PyObject *mask, PyObject *roi, Py_ssize_t *pixels)
{
    Grid m, r;
    if (open_grid(&m, mask, 0) < 0) return -1;
    *pixels = m.h * m.w;
    int status = 0;
    if (roi != Py_None) {
        status = open_grid(&r, roi, 1);
        if (status == 0) {
            status = count_region(c, &m, &r);
            PyBuffer_Release(&r.view);
        }
    } else {
        c->total = *pixels;
        for (Py_ssize_t y = 0; y < m.h; y++) {
            const unsigned char *row = row_at(&m, y);
            if (m.dx == 1)
                count_bytes(c, row, m.w);
            else
                for (Py_ssize_t x = 0; x < m.w; x++)
                    c->bins[row[x * m.dx]]++;
        }
    }
    PyBuffer_Release(&m.view);
    return status;
}

// Read rows as a stream to bound memory use.
static int count_rows(Counter *c, PyObject *mask)
{
    PyObject *rows = PyObject_GetIter(mask);
    if (!rows)
        return -1;
    Py_ssize_t width = -1, y = 0;
    PyObject *row;
    while ((row = PyIter_Next(rows)) != NULL) {
        int binary = PyBytes_Check(row);
        if (!binary && !PyList_Check(row) && !PyTuple_Check(row)) {
            PyErr_Format(PyExc_TypeError, "row %zd must be a list, tuple or bytes", y);
            goto error;
        }
        Py_ssize_t size = binary ? PyBytes_Size(row) : sc_size(row);
        if (width == -1)
            width = size;
        if (size == 0 || size != width) {
            PyErr_Format(PyExc_ValueError, "empty or uneven row at index %zd", y);
            goto error;
        }
        if (size > PY_SSIZE_T_MAX - c->total) {
            PyErr_SetString(PyExc_OverflowError, "mask is too large");
            goto error;
        }
        c->total += size;
        if (binary) {
            count_bytes(c, (const unsigned char *)PyBytes_AsString(row), size);
        } else {
            for (Py_ssize_t x = 0; x < size; x++) {
                PyObject *pixel = sc_item(row, x);
                if (!PyLong_CheckExact(pixel)) {
                    PyErr_Format(PyExc_TypeError, "expected integer at [%zd][%zd]", y, x);
                    goto error;
                }
                long label = PyLong_AsLong(pixel);
                if (label < 0 || label > 255 || !c->allowed[label]) {
                    PyErr_Format(PyExc_ValueError, "unassigned label at [%zd][%zd]", y, x);
                    goto error;
                }
                c->bins[label]++;
            }
        }
        Py_DECREF(row);
        y++;
    }
    Py_DECREF(rows);
    if (PyErr_Occurred())
        return -1;
    if (y == 0) {
        PyErr_SetString(PyExc_ValueError, "mask must have at least one row");
        return -1;
    }
    return 0;
error:
    Py_DECREF(row);
    Py_DECREF(rows);
    return -1;
}

static PyObject *analyze(PyObject *self, PyObject *args, PyObject *kwargs)
{
    (void)self;
    static char *names[] = {"mask", "tumor", "stroma", "background", "exclude", "roi", NULL};
    PyObject *mask, *t = NULL, *s = NULL, *b = NULL, *exclude = NULL, *roi = Py_None;
    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|$OOOOO:analyze", names,
                                     &mask, &t, &s, &b, &exclude, &roi))
        return NULL;

    // Labels have to be disjoint.
    Counter c = {0};
    int tumor = add_label(&c, t, 1);
    if (tumor < 0) return NULL;
    int stroma = add_label(&c, s, 2);
    if (stroma < 0) return NULL;
    int background = add_label(&c, b, 0);
    if (background < 0) return NULL;
    if (exclude) {
        if (!PyList_Check(exclude) && !PyTuple_Check(exclude)) {
            PyErr_SetString(PyExc_TypeError, "exclude must be a list or tuple of labels");
            return NULL;
        }
        for (Py_ssize_t i = 0; i < sc_size(exclude); i++)
            if (add_label(&c, sc_item(exclude, i), -1) < 0)
                return NULL;
    }

    // Reject unknown labels before returning any counts.
    Py_ssize_t pixels = 0;
    int status = (roi != Py_None || PyObject_CheckBuffer(mask))
                 ? count_grid(&c, mask, roi, &pixels) : count_rows(&c, mask);
    if (status < 0) return NULL;
    Py_ssize_t *count = c.bins;
    for (int i = 0; i < 256; i++) {
        if (count[i] && !c.allowed[i]) {
            PyErr_Format(PyExc_ValueError, "unassigned label %d (%zd pixels)", i, count[i]);
            return NULL;
        }
    }

    // Only tumor and stroma contribute to the denominator.
    Py_ssize_t tissue = count[tumor] + count[stroma];
    PyObject *result = Py_BuildValue(
        "{s:n, s:n, s:n, s:n, s:N, s:N}",
        "tumor_pixels", count[tumor],
        "stroma_pixels", count[stroma],
        "background_pixels", count[background],
        "excluded_pixels", c.total - tissue - count[background],
        "tumor_percentage", tissue ? PyFloat_FromDouble(100.0 * count[tumor] / tissue)
                                   : Py_NewRef(Py_None),
        "stroma_percentage", tissue ? PyFloat_FromDouble(100.0 * count[stroma] / tissue)
                                    : Py_NewRef(Py_None));
    if (result && roi != Py_None) {
        PyObject *sizes = Py_BuildValue("{s:n, s:n}", "roi_pixels", c.total,
                                        "outside_roi_pixels", pixels - c.total);
        if (!sizes || PyDict_Update(result, sizes) < 0) Py_CLEAR(result);
        Py_XDECREF(sizes);
    }
    return result;
}

PyObject *sc_create_dots(PyObject *, PyObject *, PyObject *);

static PyMethodDef methods[] = {
    {"create_dots", (PyCFunction)(void(*)(void))sc_create_dots, METH_VARARGS | METH_KEYWORDS,
     "create_dots(input_section, output_name, *, mpp=0, spacing=0, level=-1)\n--\n\n"
     "Write a standalone research viewer for pancreatic H&E. Return the HTML path. "
     "mpp is source micrometers per pixel. spacing is measured in analysis pixels. "
     "Use one local color image. Tissue classes are experimental candidates."},
    {"analyze", (PyCFunction)(void(*)(void))analyze, METH_VARARGS | METH_KEYWORDS,
     "analyze(mask, *, tumor=1, stroma=2, background=0, exclude=(), roi=None)\n--\n\n"
     "Count a 2D uint8 mask or an iterable of list, tuple or bytes rows.\n"
     "With a matching 2D ROI, count only positions marked 1 or 255. Zero skips.\n"
     "Labels must be distinct integers in 0..255. Unknown labels raise ValueError.\n"
     "Only tumor and stroma contribute to percentages. Both are None if absent."},
    {"tumor_roi", (PyCFunction)(void(*)(void))tumor_roi, METH_VARARGS | METH_KEYWORDS,
     "tumor_roi(mask, radius_px, *, tumor=1)\n--\n\n"
     "Return a read-only 2D byte mask of pixel centers at most radius_px from tumor.\n"
     "Uses Euclidean distance on a square pixel grid. Includes tumor itself."},
    {NULL, NULL, 0, NULL}
};

static struct PyModuleDef module = {
    PyModuleDef_HEAD_INIT,
    .m_name = "stromacount",
    .m_doc = "Inspect pancreatic H&E images and measure labeled tissue masks.",
    .m_size = -1,
    .m_methods = methods,
};

PyMODINIT_FUNC PyInit_stromacount(void)
{
    return PyModule_Create(&module);
}
