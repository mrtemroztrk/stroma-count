// A two-dimensional buffer with byte strides.
#include <limits.h>
#include <stdint.h>

typedef struct {
    Py_buffer view;
    Py_ssize_t h, w, dy, dx;
} Grid;

static const unsigned char *row_at(const Grid *g, Py_ssize_t y)
{
    return (const unsigned char *)g->view.buf + y * g->dy;
}

// Materialize nested sequences once for repeated row access.
static int open_grid(Grid *g, PyObject *obj, int binary)
{
    if (PyObject_CheckBuffer(obj)) {
        Py_buffer *v = &g->view;
        if (PyObject_GetBuffer(obj, v, PyBUF_FORMAT | PyBUF_STRIDES) < 0)
            return -1;
        if (v->ndim != 2 || v->itemsize != 1 || !v->format ||
            (strcmp(v->format, "B") && !(binary && !strcmp(v->format, "?")))) {
            PyErr_SetString(PyExc_TypeError, binary ? "expected a 2D uint8 or bool ROI"
                                                    : "expected a 2D uint8 mask");
            PyBuffer_Release(v);
            return -1;
        }
        g->h = v->shape[0];
        g->w = v->shape[1];
        if (g->h <= 0 || g->w <= 0 || g->h > PY_SSIZE_T_MAX / g->w ||
            g->h * g->w != v->len) {
            PyErr_SetString(PyExc_ValueError, "invalid or empty mask dimensions");
            PyBuffer_Release(v);
            return -1;
        }
        g->dy = v->strides[0];
        g->dx = v->strides[1];
        return 0;
    }

    if (!PyList_Check(obj) && !PyTuple_Check(obj)) {
        PyErr_SetString(PyExc_TypeError, "ROI operations require a 2D buffer, list or tuple");
        return -1;
    }
    g->h = sc_size(obj);
    if (!g->h) {
        PyErr_SetString(PyExc_ValueError, "empty grid");
        return -1;
    }
    PyObject *data = NULL;
    for (Py_ssize_t y = 0; y < g->h; y++) {
        PyObject *row = sc_item(obj, y);
        if (!PyBytes_Check(row) && !PyTuple_Check(row) && !PyList_Check(row)) {
            PyErr_SetString(PyExc_TypeError, "expected list, tuple or bytes rows");
            goto error;
        }
        Py_ssize_t w = PyBytes_Check(row) ? PyBytes_Size(row) : sc_size(row);
        if (!w || (y && w != g->w) || g->h > PY_SSIZE_T_MAX / w) {
            PyErr_SetString(PyExc_ValueError, "empty, uneven or oversized grid");
            goto error;
        }
        if (!y) {
            g->w = g->dy = w;
            g->dx = 1;
            data = PyBytes_FromStringAndSize(NULL, g->h * w);
            if (!data) return -1;
        }
        unsigned char *dst = (unsigned char *)PyBytes_AsString(data) + y * w;
        if (PyBytes_Check(row)) {
            memcpy(dst, PyBytes_AsString(row), w);
            continue;
        }
        for (Py_ssize_t x = 0; x < w; x++) {
            PyObject *p = sc_item(row, x);
            if (!PyLong_CheckExact(p) && !(binary && PyBool_Check(p))) {
                PyErr_Format(PyExc_TypeError, "expected integer at [%zd][%zd]", y, x);
                goto error;
            }
            long value = PyLong_AsLong(p);
            if (value < 0 || value > 255) {
                PyErr_Format(PyExc_ValueError, "pixel outside 0..255 at [%zd][%zd]", y, x);
                goto error;
            }
            dst[x] = (unsigned char)value;
        }
    }
    int rc = PyObject_GetBuffer(data, &g->view, PyBUF_SIMPLE);
    Py_DECREF(data);
    return rc;
error:
    Py_XDECREF(data);
    return -1;
}

// A nonzero ROI selects a pixel.
static int count_region(Counter *c, const Grid *mask, const Grid *roi)
{
    if (mask->h != roi->h || mask->w != roi->w) {
        PyErr_SetString(PyExc_ValueError, "mask and ROI shapes must match");
        return -1;
    }
    for (Py_ssize_t y = 0; y < mask->h; y++) {
        const unsigned char *p = row_at(mask, y), *q = row_at(roi, y);
        Py_ssize_t x = 0;
        while (x < mask->w) {
            unsigned char flag = q[x * roi->dx];
            if (flag != 0 && flag != 1 && flag != 255) {
                PyErr_Format(PyExc_ValueError, "ROI must use 0, 1 or 255 at [%zd][%zd]", y, x);
                return -1;
            }
            // Process uniform blocks together.
            if (mask->dx == 1 && roi->dx == 1 && x <= mask->w - 16 &&
                memcmp(q+x, q+x+1, 15) == 0) {
                if (flag) {
                    count_bytes(c, p+x, 16);
                    c->total += 16;
                }
                x += 16;
            } else {
                if (flag) {
                    c->bins[p[x * mask->dx]]++;
                    c->total++;
                }
                x++;
            }
        }
    }
    return 0;
}

// Expand each horizontal tumor run by a disk.
// Each row extends to the largest dx with dx*dx + dy*dy <= r*r.
static int draw_region(const Grid *m, int tumor, int radius, unsigned char *dst)
{
    Py_ssize_t max_y = radius < m->h ? radius : m->h - 1;
    Py_ssize_t dx = radius < m->w ? radius : m->w - 1;
    Py_ssize_t *span = PyMem_Calloc((size_t)max_y + 1, sizeof(*span));
    if (!span) {
        PyErr_NoMemory();
        return -1;
    }
    for (Py_ssize_t dy = 0; dy <= max_y; dy++) {
        while ((int64_t)dx * dx + (int64_t)dy * dy > (int64_t)radius * radius)
            dx--;
        span[dy] = dx;
    }
    for (Py_ssize_t y = 0; y < m->h; y++) {
        const unsigned char *p = row_at(m, y);
        Py_ssize_t x = 0;
        while (x < m->w) {
            if (m->dx == 1) {
                const unsigned char *hit = memchr(p+x, tumor, m->w-x);
                if (!hit) break;
                x = hit - p;
            } else {
                while (x < m->w && p[x * m->dx] != tumor) x++;
                if (x == m->w) break;
            }
            Py_ssize_t start = x;
            while (x < m->w && p[x * m->dx] == tumor) x++;
            for (Py_ssize_t dy = 0; dy <= max_y; dy++) {
                dx = span[dy];
                Py_ssize_t left = start > dx ? start - dx : 0;
                Py_ssize_t right = m->w - x > dx ? x + dx : m->w;
                if (dy < m->h - y)
                    memset(dst + (y+dy)*m->w + left, 1, right-left);
                if (dy && dy <= y)
                    memset(dst + (y-dy)*m->w + left, 1, right-left);
            }
        }
    }
    PyMem_Free(span);
    return 0;
}

static PyObject *tumor_roi(PyObject *self, PyObject *args, PyObject *kwargs)
{
    (void)self;
    static char *names[] = {"mask", "radius_px", "tumor", NULL};
    PyObject *mask, *radius, *label = NULL;
    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "OO|$O:tumor_roi", names,
                                     &mask, &radius, &label)) return NULL;
    if (!PyLong_CheckExact(radius)) {
        PyErr_SetString(PyExc_TypeError, "radius_px must be an integer");
        return NULL;
    }
    long r = PyLong_AsLong(radius);
    if (r < 0 || r > INT_MAX) {
        PyErr_SetString(PyExc_ValueError, "radius_px must be in 0..INT_MAX");
        return NULL;
    }
    Counter labels = {0};
    int tumor = add_label(&labels, label, 1);
    if (tumor < 0) return NULL;
    Grid m;
    if (open_grid(&m, mask, 0) < 0) return NULL;
    PyObject *raw = PyBytes_FromStringAndSize(NULL, m.h * m.w);
    if (raw) {
        unsigned char *dst = (unsigned char *)PyBytes_AsString(raw);
        memset(dst, 0, m.h * m.w);
        if (draw_region(&m, tumor, (int)r, dst) < 0) Py_CLEAR(raw);
    }
    PyBuffer_Release(&m.view);
    if (!raw) return NULL;

    // Keep the owner alive through the returned memoryview.
    PyObject *view = PyMemoryView_FromObject(raw);
    Py_DECREF(raw);
    if (!view) return NULL;
    PyObject *result = PyObject_CallMethod(view, "cast", "s(nn)", "B", m.h, m.w);
    Py_DECREF(view);
    return result;
}
