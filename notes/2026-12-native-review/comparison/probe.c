/* Host diagnostic. Link directly against the three pinned, unmodified app files. */
#include "original_android_raster.h"
#include "original_trace_controls.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct original_kleinian_complex Point;
#define CHECK(t) do { if (!(t)) { fprintf(stderr,"probe:%d failed %s\n",__LINE__,#t); exit(1); } } while(0)

/* Position checks do not derive their expected masks from either rasterizer. */
static void check_landmarks(void) {
    const Point p[] = {{0,0},{1,0},{2,1}};
    const Point q[] = {{0,0},{0,1},{1,2}};
    uint8_t a[24], b[24];
    for (int i=0; i<2; ++i) {
        const Point *v = i ? q : p;
        CHECK(original_kleinian_rasterize_rgba(v,3,3-i,2+i,a,24));
        CHECK(original_android_rasterize_rgba(v,3,3-i,2+i,b,24));
        for (int j=0; j<6; ++j) {
            CHECK(a[4*j] == ((j==0 || j==2-i || j==5) ? 0 : 255));
            CHECK(b[4*j] == ((j==0 || j==1+i || j==5) ? 0 : 255));
        }
        CHECK(!original_android_rasterize_rgba(v,3,3-i,2+i,b,23));
    }
}

/* Each mask is lossless. Reject non-opaque or non-binary pixels before packing. */
static void emit(const uint8_t *rgba, size_t pixels) {
    unsigned byte=0;
    putchar('\t');
    for (size_t i=0; i<pixels; ++i) {
        const uint8_t *p = rgba+4*i;
        CHECK((p[0]==0 || p[0]==255) && p[0]==p[1] && p[1]==p[2] && p[3]==255);
        if (!p[0]) byte |= 1u << (i%8);
        if (i%8==7 || i+1==pixels) { printf("%02x",byte); byte=0; }
    }
}

static void render(const char *name, int w, int h, size_t request, int drag) {
    struct original_trace_controls ctrl;
    initialize_original_trace_controls(&ctrl);
    if (drag>=0) {
        /* Same capture and release coordinates as qemu-original-trace-controls.sh. */
        const float x = drag%2 ? 240.f : 80.f;
        CHECK(begin_original_trace_drag(&ctrl,x,71.f,w,h));
        CHECK(update_original_trace_drag(&ctrl,x+(drag<2?26.f:0.f),drag<2?71.f:97.f,w,h));
        end_original_trace_drag(&ctrl);
    }
    Point a,b;
    original_trace_controls_to_traces(&ctrl,&a,&b);
    size_t cap=original_kleinian_point_capacity(request), n=0;
    size_t np=(size_t)w*h;
    struct original_kleinian_queue_item *queue=calloc(cap,sizeof(*queue));
    Point *pts=calloc(cap,sizeof(*pts));
    uint8_t *old=malloc(4*np), *row=malloc(4*np);
    CHECK(queue && pts && old && row);
    CHECK(original_kleinian_generate_points_from_traces(a,b,request,queue,cap,pts,cap,&n));
    CHECK(n==cap);
    CHECK(original_kleinian_rasterize_rgba(pts,n,w,h,old,4*np));
    CHECK(original_android_rasterize_rgba(pts,n,w,h,row,4*np));
    for (int x=0;x<w;++x) for (int y=0;y<h;++y)
        CHECK(!memcmp(old+4*(x*h+y),row+4*(y*w+x),4));
    printf("%s\t%d\t%d\t%zu\t%zu\t%.17g\t%.17g\t%.17g\t%.17g",
           name,w,h,request,n,a.re,a.im,b.re,b.im);
    emit(old,np); emit(row,np); putchar('\n');
    free(queue); free(pts); free(old); free(row);
}

int main(void) {
    check_landmarks();
    puts("id\tw\th\trequest\tpoints\ta_re\ta_im\tb_re\tb_im\thistorical\trow");
    render("default",320,640,10000,-1);
    render("trace-a",320,640,10000,0);
    render("trace-b",320,640,10000,1);
    render("trace-a-im",320,640,10000,2);
    render("trace-b-im",320,640,10000,3);
    render("wide",640,320,10000,-1);
    render("odd-tall",317,509,10000,-1);
    render("odd-wide",509,317,10000,-1);
    render("square",800,800,10000,-1);
    render("tiny",3,2,4,-1);
    render("tiny-tall",2,3,4,-1);
    render("sparse",17,9,7,-1);
    render("sparse-tall",9,17,7,-1);
    return fflush(stdout)==0 && !ferror(stdout) ? 0 : 1;
}
