#pragma once
#include "Bank.h"

namespace reborn {
struct StereoFrame {double l=0,r=0;};
// The first frame of a voice's current loop can lie on a distant disk page.
// Retain the decoded pair so crossing the seam does not reread that page.
struct LoopFirstSample {
    int frame=-1;
    StereoFrame value;
};
struct SourceView {
    const Sample& sample;
    StreamCache* cache;
    int lane,lo,hi;
    bool offline;
    FrameRange loop{};
    LoopFirstSample* first=nullptr;

    bool readLinear(int t,double f,int head,StereoFrame& value,bool probe)const{
        const int u=std::min(hi-1,t+1);
        auto& s=sample;
        if(s.file>=0&&t>=StreamCache::page&&t<s.frames-StreamCache::page)
            return cache->get(lane+head*64,s.file,t,u==t?0.:f,offline,value.l,value.r,probe);
        const bool tail=s.file>=0&&t>=s.frames-StreamCache::page;
        const int base=tail?s.frames-StreamCache::page:0;
        const auto& left=tail?s.tailL:s.l;
        const auto& right=tail?s.tailR:s.r;
        value.l=left[t-base]+(left[u-base]-left[t-base])*f;
        value.r=right.empty()?value.l:right[t-base]+(right[u-base]-right[t-base])*f;
        return true;
    }
    bool read(double pos,int head,StereoFrame& value,bool probe=false)const{
        const int frame=int(pos);
        const double fraction=pos-frame;
        if(first && frame+1==loop.limit && fraction>0.){
            if(first->frame!=loop.first){
                if(!readLinear(loop.first,0.,head,first->value,probe))return false;
                first->frame=loop.first;
            }
            if(frame==loop.first){value=first->value;return true;}
            if(!readLinear(frame,0.,head,value,probe))return false;
            value.l+=(first->value.l-value.l)*fraction;
            value.r+=(first->value.r-value.r)*fraction;
            return true;
        }
        if(!readLinear(frame,fraction,head,value,probe))return false;
        if(first && frame==loop.first && fraction==0.){
            first->frame=frame;
            first->value=value;
        }
        return true;
    }
    void prefetch(int head,double pos,int direction)const{
        if(sample.file<0)return;
        int n=int(std::clamp(pos,double(lo),double(hi-1)));
        cache->prime(lane+64*head,sample.file,n,sample.frames);
        cache->ahead(lane+64*head,sample.file,n,sample.frames,direction);
    }
};

// Two overlapping read heads. The anchor follows the independent transport,
// while each head advances at the pitched sample rate.
struct GrainPair {
    struct Head {double pos=0,pan=0,weight=0;int direction=1;};
    Head head[2];
    int latest=0,phase=0,hop=0;
    unsigned seed=1;
    double random(){
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        return seed/2147483648.-1.;
    }
    static double wrap(double x,int lo,int hi){
        if(x>=lo&&x<hi)return x;
        double span=hi-lo;
        return lo+std::fmod(std::fmod(x-lo,span)+span,span);
    }
    // Search near the nominal onset for a matching waveform. A bounded
    // coarse pass plus refinement keeps work independent of sample length.
    double align(const SourceView& src,double anchor,double old,double step,int lo,int hi)const{
        int radius=std::min({int(.006*src.sample.rate),int(std::min(1200.,std::abs(step)*hop*.45)),(hi-lo)/4,1200});
        if(radius<2||std::abs(anchor-old)<.0001)return anchor;
        constexpr int points=12;
        double ref[points],power=0;
        const double stride=step*std::clamp(hop/100,1,6);
        for(int i=0;i<points;i++){
            StereoFrame v;
            if(!src.read(wrap(old+stride*i,lo,hi),latest,v,true))return anchor;
            ref[i]=v.l+v.r;power+=ref[i]*ref[i];
        }
        if(power<1.e-10)return anchor;
        double best=-2;
        int shift=0;
        auto evaluate=[&](int offset){
            if(anchor+offset<lo||anchor+offset>=hi)return;
            double dot=0,energy=0;
            for(int i=0;i<points;i++){
                StereoFrame v;
                if(!src.read(wrap(anchor+offset+stride*i,lo,hi),1-latest,v,true))return;
                double x=v.l+v.r;dot+=x*ref[i];energy+=x*x;
            }
            double score=2*dot/(energy+power)-.002*std::abs(offset)/radius;
            if(score>best){best=score;shift=offset;}
        };
        int coarse=std::max(1,radius/24);
        for(int d=-coarse*24;d<=coarse*24;d+=coarse)if(std::abs(d)<=radius)evaluate(d);
        int centre=shift;
        for(int d=1;d<coarse;d++){
            if(centre+d<=radius)evaluate(centre+d);
            if(centre-d>=-radius)evaluate(centre-d);
        }
        return wrap(anchor+shift,lo,hi);
    }
    StereoFrame tick(const SourceView& src,double anchor,double step,int halfLength,
                     double scatter,double width,int lo,int hi,bool loop){
        if(hop==0){
            hop=halfLength;
            head[0]={anchor,0,1};head[1]={anchor,0,0};
            phase=0;latest=0;
        }
        if(phase>=hop){
            double start=anchor;
            if(scatter>0){
                double limit=std::min(scatter,double(hi-lo-1));
                double left=std::max(double(lo),anchor-limit),right=std::min(double(hi-1),anchor+limit);
                start=left+(random()+1)*.5*(right-left);
            }
            else start=align(src,anchor,head[latest].pos,step,lo,hi);
            latest=1-latest;
            head[latest]={start,random()*width,0};
            phase=0;hop=halfLength;
        }
        if(phase%32==0){
            for(int h=0;h<2;h++)src.prefetch(h,head[h].pos,step*head[h].direction>0?1:-1);
        }
        double t=double(phase)/hop;
        double weight=t*t*(3-2*t);
        head[latest].weight=weight;head[1-latest].weight=1-weight;
        StereoFrame out;
        for(int h=0;h<2;h++){
            auto& g=head[h];
            g.pos=wrap(g.pos,lo,hi);
            StereoFrame v;
            if(g.weight>0&&src.read(g.pos,h,v)){
                out.l+=v.l*g.weight*(1-g.pan);
                out.r+=v.r*g.weight*(1+g.pan);
            }
            g.pos+=step*g.direction;
            if(loop)g.pos=wrap(g.pos,lo,hi);
            else if(g.pos<lo||g.pos>=hi){
                // Reflect at a non-looping edge instead of replaying the attack.
                double extent=hi-lo-1;
                double u=std::fmod(g.pos-lo,2*extent);
                if(u<0)u+=2*extent;
                if(u>extent){u=2*extent-u;g.direction=-g.direction;}
                g.pos=lo+u;
            }
        }
        ++phase;
        return out;
    }
};
}
