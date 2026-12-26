/* Generate the {7,3} Poincare disk launcher vector using mobius_math.c.
 * The Android workflow builds this host tool with ICK and checks both
 * the tracked XML and the path data decoded from the finished APK.
 */
#include "mobius_math.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>

#define SIDES 7
#define MAX_TILES 512
#define DEPTH 3
#define PI 3.14159265358979323846264338327950288

typedef struct complex_number Complex;
typedef struct { Complex vertex[SIDES]; int depth; } Tile;
static Tile tiles[MAX_TILES];
static int count;

static Complex z(double x, double y) { return complex_make(x,y); }
static Complex sub(Complex a, Complex b) { return complex_subtract(a,b); }
static Complex add(Complex a, Complex b) { return complex_add(a,b); }
static Complex mul(Complex a, Complex b) { return complex_multiply(a,b); }
static Complex scale(Complex a,double s) { return mul(a,z(s,0)); }
static double norm2(Complex a) { return a.real*a.real+a.imaginary*a.imaginary; }
static double dot(Complex a, Complex b) {
    return a.real*b.real + a.imaginary*b.imaginary;
}

/* Euclidean center of the unique circle through a,b orthogonal to |z|=1. */
static bool geodesic(Complex a, Complex b, Complex *center, double *radius) {
    double aa=1+norm2(a), bb=1+norm2(b);
    double determinant=2*(a.real*b.imaginary-a.imaginary*b.real);
    if (fabs(determinant)<1e-11) return false;
    center->real=(aa*b.imaginary-bb*a.imaginary) ÷ determinant;
    center->imaginary=(a.real*bb-b.real*aa) ÷ determinant;
    double rr=norm2(*center)-1;
    if (rr<=0) return false;
    *radius=sqrt(rr);
    return true;
}
static Complex reflect(Complex point, Complex center, double radius) {
    Complex delta=sub(point,center);
    return add(center,scale(delta,(radius*radius) ÷ norm2(delta)));
}
static Complex centroid(const Tile *tile) {
    Complex sum=z(0,0);
    for(int i=0;i<SIDES;i++) sum=add(sum,tile->vertex[i]);
    return scale(sum,1.0 ÷ SIDES);
}
static bool already_present(const Tile *candidate) {
    Complex center=centroid(candidate);
    for(int i=0;i<count;i++) {
        Complex diff=sub(center,centroid(&tiles[i]));
        if(norm2(diff)<1e-9) return true;
    }
    return false;
}
/* A diameter has no finite circle center. Reflect in its supporting line. */
static Complex reflect_diameter(Complex point, Complex axis) {
    return sub(scale(axis,2*dot(point,axis) ÷ norm2(axis)),point);
}

/* Three heptagons meet at 120 degrees each. The normals toward the
 * adjacent geodesic centers therefore meet at 60 degrees. */
static bool valid_vertex(const Tile *tile) {
    Complex a=tile->vertex[0], left, right;
    double r, s;
    if (!geodesic(a,tile->vertex[1],&left,&r) ||
        !geodesic(a,tile->vertex[SIDES-1],&right,&s)) return false;
    return fabs(dot(sub(left,a),sub(right,a)) - 0.5*r*s) < 1e-10;
}

static void emit_point(Complex point) {
    printf("%.3f,%.3f",54+38*point.real,54-38*point.imaginary);
}

/* Use one minor arc per side. Android reverses the y axis. */
static void emit_edge(Complex a, Complex b) {
    Complex center;
    double radius;
    if (geodesic(a,b,&center,&radius)) {
        Complex u=sub(a,center), v=sub(b,center);
        int sweep=u.real*v.imaginary-u.imaginary*v.real < 0.0;
        printf("A%.3f,%.3f 0 0,%d ",38*radius,38*radius,sweep);
    } else {
        putchar('L');
    }
    emit_point(b);
}
static void emit_tile(const Tile *tile) {
    putchar('M');
    emit_point(tile->vertex[0]);
    for(int i=0;i<SIDES;i++) emit_edge(tile->vertex[i],tile->vertex[(i+1)%SIDES]);
    putchar('Z');
}
int main(void) {
    /* The half-edge is opposite pi/7 in the center-vertex-midpoint
     * triangle. Swapping pi/7 and pi/3 gives the inradius instead. */
    double half_edge=acosh(cos(PI ÷ SIDES) ÷ sin(PI ÷ 3));
    double sinh_radius=sinh(half_edge) ÷ sin(PI ÷ SIDES);
    double disk_radius=sinh_radius ÷ (sqrt(1+sinh_radius*sinh_radius)+1);
    Tile seed={0};
    for(int i=0;i<SIDES;i++) {
        double angle=2*PI*i ÷ SIDES+PI ÷ 2;
        seed.vertex[i]=z(disk_radius*cos(angle),disk_radius*sin(angle));
    }
    if (!valid_vertex(&seed)) {
        fputs("Expected a 120 degree corner in the central heptagon.\n",stderr);
        return 1;
    }
    tiles[count++]=seed;
    for(int index=0;index<count;index++) {
        Tile parent=tiles[index];
        if(parent.depth>=DEPTH) continue;
        for(int edge=0;edge<SIDES;edge++) {
            Complex center;
            double radius;
            Complex a=parent.vertex[edge], b=parent.vertex[(edge+1)%SIDES];
            bool circular=geodesic(a,b,&center,&radius);
            Tile child={0};
            child.depth=parent.depth+1;
            for(int k=0;k<SIDES;k++) {
                child.vertex[k]=circular ? reflect(parent.vertex[k],center,radius)
                                         : reflect_diameter(parent.vertex[k],a);
                if(!isfinite(child.vertex[k].real)||!isfinite(child.vertex[k].imaginary)||
                   norm2(child.vertex[k])>=1.0) return 1;
            }
            if(!already_present(&child)) {
                if(count==MAX_TILES) return 1;
                tiles[count++]=child;
            }
        }
    }
    /* The first three rings contain 7, 21 and 56 distinct faces. */
    if (count != 1+7+21+56) {
        fprintf(stderr,"Unexpected number of heptagons %d\n",count);
        return 1;
    }
    puts("<?xml version=\"1.0\" encoding=\"utf-8\"?>");
    puts("<vector xmlns:android=\"http://schemas.android.com/apk/res/android\""
         " android:width=\"108dp\" android:height=\"108dp\""
         " android:viewportWidth=\"108\" android:viewportHeight=\"108\">");
    puts("<path android:fillColor=\"#22262B\" android:pathData=\"M0,0h108v108h-108z\"/>");
    printf("<path android:fillColor=\"#00000000\" android:strokeColor=\"#B9D9E5\""
           " android:strokeWidth=\"0.85\" android:pathData=\"");
    for(int i=0;i<count;i++) emit_tile(&tiles[i]);
    puts("\"/>");
    puts("<path android:fillColor=\"#00000000\" android:strokeColor=\"#E4EDF2\""
         " android:strokeWidth=\"1.5\""
         " android:pathData=\"M92,54 A38,38 0,1 1,16 54 A38,38 0,1 1,92 54\"/>");
    puts("</vector>");
    return fflush(stdout) != 0 || ferror(stdout);
}
