// Hand-drawn expression frames. Rasterize on edit or frame load, never on
// a desktop tick. The live path only recovers motion from the solved rig.
#include "Model.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace {
// A host may reflect the saved strokes once before calling the rasterizer.
constexpr int pointLimit = 2 * 8192, strokeLimit = 2 * 256;
constexpr int samples = 8;

struct Interval {
    double left, right;
};
using Row = std::vector<Interval>;

// One stroke covers itself just once, including caps, joins, slow corners
// and repeated pointer samples. Keep each subrow as a union of intervals
// instead of allocating a supersampled image for every undo operation.
void merge(Row &row, double left, double right) {
    if (!(left < right)) return;
    auto it = std::lower_bound(row.begin(),row.end(),left,
                               [](Interval i,double x) { return i.right<x; });
    if (it==row.end() || it->left>right) {
        row.insert(it,{left,right});
        return;
    }
    it->left=std::min(it->left,left);
    it->right=std::max(it->right,right);
    auto last=it+1;
    while (last!=row.end() && last->left<=it->right) {
        it->right=std::max(it->right,last->right);
        ++last;
    }
    row.erase(it+1,last);
}

struct Raster {
    int width,height;
    uint8_t *bytes;
    std::vector<Row> rows;
    std::vector<double> coverage;
    int top=0,bottom=0;
    Raster(int w,int h,uint8_t *b)
        : width(w),height(h),bytes(b),rows(h*samples),coverage(w) {}

    void segment(SCInkPoint a,SCInkPoint b,double radius) {
        if (a.y>b.y) std::swap(a,b);
        const double x0=double(a.x)*width, y0=double(a.y)*height;
        const double x1=double(b.x)*width, y1=double(b.y)*height;
        const double dx=x1-x0,dy=y1-y0,len=std::hypot(dx,dy);
        const double k=len>0 ? radius/len : 0.;
        const double nx=dy*k,ny=-dx*k;
        const int start=std::max(0,int(std::floor((y0-radius)*samples)));
        const int end=std::min(height*samples,int(std::ceil((y1+radius)*samples)));
        top=std::min(top,start/samples);
        bottom=std::max(bottom,(end+samples-1)/samples);

        for (int j=start;j<end;++j) {
            const double y=(j+.5)/samples;
            double left=width,right=0.;
            const auto cap=[&](double x,double offset) {
                const double d=radius*radius-offset*offset;
                if (d<0) return;
                const double half=std::sqrt(d);
                left=std::min(left,x-half);
                right=std::max(right,x+half);
            };
            cap(x0,y-y0);
            cap(x1,y-y1);
            // Edges tangent to the two circular caps. The horizontal
            // and zero-length cases are covered entirely by cap().
            if (dy>0) {
                for (double side : {-1.,1.}) {
                    const double along=y-y0-side*ny;
                    if (along<0 || along>dy) continue;
                    const double x=x0+side*nx+dx*(along/dy);
                    left=std::min(left,x);
                    right=std::max(right,x);
                }
            }
            merge(rows[j],std::max(0.,left),std::min(double(width),right));
        }
    }

    void stroke(const SCInkPoint *points,const SCInkStroke &s) {
        if (s.opacity==0) return;
        const double radius=.5*std::min(width,height)*s.width;
        top=height; bottom=0;
        if (s.count==1) segment(points[0],points[0],radius);
        for (int i=1;i<s.count;++i) segment(points[i-1],points[i],radius);
        const int color[4]={s.color>>16,(s.color>>8)&255,s.color&255,255};
        for (int y=top;y<bottom;++y) {
            int begin=width,end=0;
            for (int j=y*samples;j<(y+1)*samples;++j) {
                for (auto interval:rows[j]) {
                    const int first=int(interval.left),last=int(std::ceil(interval.right));
                    begin=std::min(begin,first);
                    end=std::max(end,last);
                    // Horizontal pixel coverage is integrated exactly.
                    for (int x=first;x<last;++x)
                        coverage[x]+=std::min(x+1.,interval.right)-std::max(double(x),interval.left);
                }
                rows[j].clear();
            }
            for (int x=begin;x<end;++x) {
                const double alpha=s.opacity*std::clamp(coverage[x]/samples,0.,1.);
                coverage[x]=0;
                if (alpha<=0) continue;
                auto *dst=bytes+4*(y*width+x);
                for (int k=0;k<4;++k) {
                    const double src=s.erase ? 0. : color[k];
                    dst[k]=uint8_t(dst[k]*(1-alpha)+src*alpha+.5);
                }
            }
        }
    }
};

using shadow::V3;
using shadow::dot;
using shadow::length;
using shadow::cross;

V3 column(const float *m,int i) { return {m[i],m[4+i],m[8+i]}; }
V3 transform(const float *m,V3 point) {
    return column(m,0)*point.x+column(m,1)*point.y+column(m,2)*point.z+column(m,3);
}
float bounded(double x,double lo,double hi,double fallback=0) {
    return std::isfinite(x) ? float(std::clamp(x,lo,hi)) : float(fallback);
}
} // namespace

int32_t sc_face_ink_raster(const SCInkPoint *points,int32_t pointCount,
                           const SCInkStroke *strokes,int32_t strokeCount,
                           int32_t width,int32_t height,uint8_t *rgba,int32_t bytes) {
    // Validate the entire frame before touching the previous preview.
    if (!rgba || width<1 || height<1 || width>1024 || height>1024 ||
        bytes!=4*width*height || pointCount<0 || pointCount>pointLimit ||
        strokeCount<0 || strokeCount>strokeLimit || (pointCount && !points) ||
        (strokeCount && !strokes)) return 0;
    for (int i=0;i<pointCount;++i) {
        const auto &p=points[i];
        if (!(p.x>=0 && p.x<=1 && p.y>=0 && p.y<=1)) return 0;
    }
    int used=0;
    for (int i=0;i<strokeCount;++i) {
        const auto &s=strokes[i];
        if (s.first<0 || s.count<1 || s.count>pointCount || s.first>pointCount-s.count ||
            s.color<0 || s.color>0xffffff || (s.erase!=0 && s.erase!=1) ||
            !(s.width>=.005f && s.width<=.5f && s.opacity>=0 && s.opacity<=1)) return 0;
        used+=s.count;
        if (used>pointLimit) return 0;
    }
    std::memset(rgba,0,size_t(bytes));
    if (!strokeCount) return 1;
    Raster image(width,height,rgba);
    for (int i=0;i<strokeCount;++i) image.stroke(points+strokes[i].first,strokes[i]);
    return 1;
}

SCInkMotion sc_face_ink_motion(const SCModel *model,const SCPortrait *portrait) {
    SCInkMotion result{1,1,0,0,0,0,0,0};
    if (!model || !portrait || portrait->boneCount<=0 || portrait->boneCount>SCBoneLimit) return result;
    const auto &face=portrait->face;
    result.jaw=bounded(face.jaw,0,1);
    result.joy=bounded(face.joy,0,1);
    result.pupil=bounded(face.pupil,-1,1);
    result.articulation=bounded(face.articulation,-1,1);

    const auto &rig=model->rig;
    const auto valid=[&](int i) { return i>=0 && i<rig.count && i<portrait->boneCount; };
    if (!valid(rig.head)) return result;
    const auto head=portrait->skin[rig.head];
    const V3 x=column(head,0),y=column(head,1),z=column(head,2);
    const double det=dot(x,cross(y,z)),headHeight=length(z);
    if (!(std::abs(det)>1.e-12 && headHeight>1.e-6)) return result;
    double leftRight=0,upDown=0,total=0;
    for (int i=0;i<2;++i) {
        const int eye=rig.eye[i],pupil=rig.gaze[i];
        if (!valid(eye) || !valid(pupil)) continue;
        const auto lens=portrait->skin[eye],gaze=portrait->skin[pupil];
        // Pose.hpp compresses an eye to .14 of its height. A shared
        // squash, head-size change or camera turn must not become a blink.
        const double ratio=length(column(lens,2))/headHeight;
        const float open=bounded((ratio-.14)/.86,0,1,1);
        (i==0 ? result.openL : result.openR)=open;
        if (open<.01) continue;
        const V3 a=rig.rest[eye].at,b=rig.rest[pupil].at;
        const V3 world=transform(gaze,b)-transform(lens,a);
        // Invert only the head's linear part. Translation from the camera,
        // rig, eyelid and expression is common to both landmarks.
        const double dx=dot(world,cross(y,z))/det-(b.x-a.x);
        const double dz=dot(world,cross(x,y))/det-(b.z-a.z);
        leftRight+=open*dx;
        upDown+=open*dz/std::max(.14,ratio);
        total+=open;
    }
    if (total>0) {
        result.lookX=bounded(leftRight/(.018*total),-1,1);
        result.lookY=bounded(upDown/(.018*total),-1,1);
    }
    return result;
}
