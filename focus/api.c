#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include "model.h"
#include "fitted.h"
static int downsample(Image *im){
    int step=im->mpp>0?(int)fmax(1,round(3./im->mpp)):1;
    if(step==1)return 1;
    if(step>128||im->w<step||im->h<step)return 0;
    int w=im->w/step,h=im->h/step;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        int sum[3]={0};
        for(int j=0;j<step;++j)for(int i=0;i<step;++i){
            Byte *p=im->rgb+3*((size_t)(y*step+j)*im->w+x*step+i);
            for(int c=0;c<3;c++)sum[c]+=p[c];
        }
        for(int c=0;c<3;c++)im->rgb[3*((size_t)y*w+x)+c]=(sum[c]+step*step/2)/(step*step);
    }
    im->mpp*=step;im->w=w;im->h=h;
    return 1;
}

static int grid(const Image *im,double spacing,Mark **marks,int *count){
    double d=im->mpp>0?55./im->mpp:18.;
    if(!(d>=6&&d<=64))return 0;
    int w=im->w,h=im->h;
    if(w<d+1||h<d+1)return 0;
    double step=spacing>0?spacing:100.*d/55.,dy=step*sqrt(.75);
    size_t nx=(size_t)ceil(w/step)+1,ny=(size_t)ceil(h/dy)+1;
    if(nx*ny>300000)return -2;
    double *q=malloc(nx*ny*3*sizeof(double));if(!q)return -1;
    int n=0;
    for(int row=0;row<(int)ny;row++){
        double y=d*.5+row*dy;if(y>h-1-d*.5)break;
        for(double x=d*.5+(row%2)*step*.5;x<=w-1-d*.5;x+=step){
            // Reject bare glass before computing expensive neighborhood features.
            int hits=0;
            for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++){
                int ix=(int)round(x+i*d*.15),iy=(int)round(y+j*d*.15);
                const Byte *p=im->rgb+3*((size_t)iy*w+ix);
                hits+=p[1]<235&&(p[0]-p[1]>=10||p[2]-p[1]>=10);
            }
            if(!hits)continue;
            q[3*n]=x;q[3*n+1]=y;q[3*n+2]=d;n++;
        }
    }
    if(!n){free(q);*count=0;return 1;}
    double *cov=malloc((size_t)n*sizeof(double));
    Mark *a=malloc((size_t)n*sizeof(*a));int used=0,ok=-1;
    if(cov&&a&&sc_focus(im->rgb,w,h,q,n,&fitted,a,cov)){
        for(int i=0;i<n;i++)if(cov[i]>0)a[used++]=a[i];
        *marks=a;*count=used;ok=1;
    }else free(a);
    free(q);free(cov);
    return ok;
}
static PyObject *path_text(PyObject *o){
    PyObject *s=NULL;
    if(!PyUnicode_FSDecoder(o,&s))return NULL;
    if(!PyUnicode_GetLength(s)){Py_DECREF(s);PyErr_SetString(PyExc_ValueError,"Empty path");return NULL;}
    return s;
}
PyObject *sc_create_dots(PyObject *self,PyObject *args,PyObject *kw){
    (void)self;
    static char *keys[]={"input_section","output_name","mpp","spacing","level",NULL};
    PyObject *file,*name,*out=NULL,*src=NULL,*dst=NULL,*ext=NULL;
    double mpp=0,spacing=0;int level=-1;
    if(!PyArg_ParseTupleAndKeywords(args,kw,"OO|$ddi:create_dots",keys,&file,&name,&mpp,&spacing,&level))return NULL;
    if(!(mpp==0||(mpp>=.05&&mpp<=9))||!(spacing==0||(spacing>=6&&spacing<=500))||level< -1||level>127){
        PyErr_SetString(PyExc_ValueError,"Use mpp 0.05..9, spacing 6..500 px, level 0..127, or omit them.");return NULL;
    }
    Image im={.mpp=mpp};Mark *marks=NULL;
    int n=0,status=0;
#ifdef _WIN32
    wchar_t *in=NULL,*target=NULL;
    HANDLE handle=INVALID_HANDLE_VALUE,mapping=NULL;
#else
    int fd=-1;struct stat st,other;
#endif
    out=path_text(name);if(!out)goto fail;
    ext=PyObject_CallMethod(out,"lower",NULL);if(!ext)goto fail;
    Py_ssize_t len;const char *end=PyUnicode_AsUTF8AndSize(ext,&len);if(!end)goto fail;
    if((len<5||strcmp(end+len-5,".html"))&&(len<4||strcmp(end+len-4,".htm"))){
        PyObject *modified=PyUnicode_FromFormat("%U.html",out);Py_DECREF(out);out=modified;if(!out)goto fail;
    }
#ifdef _WIN32
    src=path_text(file);if(!src)goto fail;
    in=PyUnicode_AsWideCharString(src,NULL);if(!in)goto fail;
    target=PyUnicode_AsWideCharString(out,NULL);if(!target)goto fail;
    handle=CreateFileW(in,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(handle==INVALID_HANDLE_VALUE){PyErr_SetExcFromWindowsErrWithFilenameObject(PyExc_OSError,0,src);goto fail;}
    LARGE_INTEGER size;
    if(GetFileType(handle)!=FILE_TYPE_DISK || !GetFileSizeEx(handle,&size) ||
       size.QuadPart<8 || (uint64_t)size.QuadPart>SIZE_MAX){
        PyErr_SetString(PyExc_ValueError,"Not a readable image file");goto fail;
    }
    HANDLE other=CreateFileW(target,0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,
                             OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(other!=INVALID_HANDLE_VALUE){
        BY_HANDLE_FILE_INFORMATION a,b;
        int same=GetFileInformationByHandle(handle,&a)&&GetFileInformationByHandle(other,&b)&&
            a.dwVolumeSerialNumber==b.dwVolumeSerialNumber&&a.nFileIndexHigh==b.nFileIndexHigh&&
            a.nFileIndexLow==b.nFileIndexLow;
        CloseHandle(other);
        if(same){PyErr_SetString(PyExc_ValueError,"Input and output must be different files");goto fail;}
    }
    mapping=CreateFileMappingW(handle,NULL,PAGE_READONLY,0,0,NULL);
    if(!mapping){PyErr_SetExcFromWindowsErrWithFilenameObject(PyExc_OSError,0,src);goto fail;}
    const void *buf=MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);
    if(!buf){PyErr_SetExcFromWindowsErrWithFilenameObject(PyExc_OSError,0,src);goto fail;}
    Py_BEGIN_ALLOW_THREADS
    status=sc_read(buf,(size_t)size.QuadPart,&im,level);
    UnmapViewOfFile(buf);
    Py_END_ALLOW_THREADS
#else
    if(!PyUnicode_FSConverter(file,&src)||!PyUnicode_FSConverter(out,&dst))goto fail;
    const char *in=PyBytes_AsString(src),*target=PyBytes_AsString(dst);
    fd=open(in,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
    if(fd<0||fstat(fd,&st)<0){PyErr_SetFromErrnoWithFilenameObject(PyExc_OSError,file);goto fail;}
    if(!S_ISREG(st.st_mode)||st.st_size<8||(uint64_t)st.st_size>SIZE_MAX){
        PyErr_SetString(PyExc_ValueError,"Not a readable image file");goto fail;
    }
    if(!stat(target,&other)&&other.st_dev==st.st_dev&&other.st_ino==st.st_ino){
        PyErr_SetString(PyExc_ValueError,"Input and output must be different files");goto fail;
    }
    void *buf=mmap(NULL,(size_t)st.st_size,PROT_READ,MAP_PRIVATE,fd,0);
    if(buf==MAP_FAILED){PyErr_SetFromErrnoWithFilenameObject(PyExc_OSError,file);goto fail;}
    Py_BEGIN_ALLOW_THREADS
    status=sc_read(buf,st.st_size,&im,level);
    munmap(buf,st.st_size);
    Py_END_ALLOW_THREADS
#endif
    if(!status){
        PyErr_SetString(PyExc_ValueError,"Unsupported, corrupt, or oversized color image or layer. Use RGB TIFF/BigTIFF, PNG, JPEG, BMP or PPM.");goto fail;
    }
    if(mpp&&strcmp(im.format,"TIFF")&&strcmp(im.format,"BigTIFF"))im.mpp=mpp;
    Py_BEGIN_ALLOW_THREADS
    status=downsample(&im)?grid(&im,spacing,&marks,&n):0;
    Py_END_ALLOW_THREADS
    if(status!=1){
        if(status==-1)PyErr_NoMemory();
        else PyErr_SetString(PyExc_ValueError,status==-2?"Too many spots. Increase spacing.":"Image too small or unsupported physical scale.");
        goto fail;
    }
    if(PyErr_CheckSignals()<0)goto fail;
    int write_errno;
    Py_BEGIN_ALLOW_THREADS
    status=sc_html(target,&im,marks,n,0);
    write_errno=errno;
    Py_END_ALLOW_THREADS
    if(!status){errno=write_errno;PyErr_SetFromErrnoWithFilenameObject(PyExc_OSError,out);goto fail;}
fail:
#ifdef _WIN32
    if(mapping)CloseHandle(mapping);
    if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);
    PyMem_Free(in);PyMem_Free(target);
#else
    if(fd>=0)close(fd);
#endif
    free(im.rgb);free(marks);Py_XDECREF(src);Py_XDECREF(dst);Py_XDECREF(ext);
    if(PyErr_Occurred())Py_CLEAR(out);
    return out;
}
