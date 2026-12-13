#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace reborn {
// Allocation-free, stereo insert rack. All delay storage is prepared off the
// audio thread; each processor remains warm while bypassed to avoid clicks.
struct FxProcessor {
    double sr=44100.0, phase[4]{};
    std::array<std::vector<float>,2> delay, chorus, flange, shimmer;
    std::array<std::array<std::vector<float>,4>,2> room;
    int delayPos=0, roomPos=0, chorusPos=0, flangePos=0, shimmerPos=0, hold=0;
    float held[2]{};
    double compEnv=0, compLow[2]{}, phaserState[2][4]{}, flangerFb[2]{};
    double eqX1[2][8]{},eqX2[2][8]{},eqY1[2][8]{},eqY2[2][8]{};
    double b0[8]{},b1[8]{},b2[8]{},a1[8]{},a2[8]{};
    void prepare(double rate) {
        sr=std::max(8000.0,rate);
        for(int c=0;c<2;c++){
            delay[c].assign(size_t(sr*2.1)+8,0.f);
            for(auto& line:room[c])line.assign(size_t(sr*1.8)+8,0.f);
            chorus[c].assign(size_t(sr*.12)+8,0.f);
            flange[c].assign(size_t(sr*.04)+8,0.f);
            shimmer[c].assign(size_t(sr*.16)+8,0.f);
        }
        delayPos=roomPos=chorusPos=flangePos=shimmerPos=hold=0;
        compEnv=0;compLow[0]=compLow[1]=0;std::fill(&phase[0],&phase[4],0.0);
        for(auto& c:phaserState)std::fill(c,c+4,0.0);
        for(auto& c:eqX1)std::fill(c,c+8,0.0);for(auto& c:eqX2)std::fill(c,c+8,0.0);
        for(auto& c:eqY1)std::fill(c,c+8,0.0);for(auto& c:eqY2)std::fill(c,c+8,0.0);
        std::fill(&flangerFb[0],&flangerFb[2],0.0);
    }
    void update(const float* p,double rate) {
        static constexpr double hz[8]={45,110,260,620,1450,3400,7800,15000};
        const double nyquist=std::min(19000.0,rate*.45);
        for(int i=0;i<8;i++){
            double f=std::min(hz[i],nyquist),A=std::pow(10.0,p[39+i]/40.0),w=6.283185307179586*f/rate;
            double alpha=std::sin(w)/(2.0*1.05),co=std::cos(w),a0=1+alpha/A;
            b0[i]=(1+alpha*A)/a0;b1[i]=(-2*co)/a0;b2[i]=(1-alpha*A)/a0;
            a1[i]=(-2*co)/a0;a2[i]=(1-alpha/A)/a0;
        }
    }
    static float read(const std::vector<float>& b,int pos,double back){
        int n=int(b.size()),i=(pos-int(back)%n+n)%n,j=(i+1)%n;
        float f=float(back-std::floor(back));return b[i]*(1-f)+b[j]*f;
    }
    void process(double& l,double& r,const float* p,const bool* enabled,const int* order) {
        double x[2]={l,r};
        for(int slot=0;slot<10;slot++){
            int id=order[slot];if(id<0||id>=10||!enabled[id])continue;
            double inL=x[0],inR=x[1],wetL=inL,wetR=inR;
            switch(id){
            case 0:{ // Saturator, with a tilt-dependent asymmetric colour.
                double drive=1+10*p[23]*.01,tilt=(p[24]-50)*.004,m=p[25]*.01;
                wetL=std::tanh(inL*drive*std::exp(tilt));wetR=std::tanh(inR*drive*std::exp(-tilt));
                x[0]=inL*(1-m)+wetL*m;x[1]=inR*(1-m)+wetR*m;break;
            }
            case 1:{ // Cross-fed ping-pong delay.
                int n=int(delay[0].size());double ms=40+1800*p[26]*.01;
                double d=std::clamp(ms*.001*sr,1.0,double(n-2)),fb=std::min(.92,p[27]*.01),mix=p[28]*.01;
                wetL=read(delay[0],delayPos,d);wetR=read(delay[1],delayPos,d);
                delay[0][delayPos]=float(inL+wetR*fb);delay[1][delayPos]=float(inR+wetL*fb);
                x[0]=inL*(1-mix)+wetL*mix;x[1]=inR*(1-mix)+wetR*mix;
                delayPos=(delayPos+1)%n;break;
            }
            case 2:{ // Four decorrelated feedback taps form a compact room tail.
                int n=int(room[0][0].size());double size=(.025+1.35*p[29]*.01)*(.5+p[3]*.01),damp=.05+.9*p[30]*.01,mix=p[31]*.01*(.5+p[3]*.01);
                double dl=0,dr=0;const double ratio[4]={.71,.89,1.07,1.31};
                for(int k=0;k<4;k++){
                    int back=std::max(1,int(sr*size*ratio[k]));
                    int at=(roomPos+n-back%n)%n;
                    double a=room[0][k][at],b=room[1][k][at];
                    room[0][k][roomPos]=float(inL*.24+(a*(1-damp)+b*damp)*.72);
                    room[1][k][roomPos]=float(inR*.24+(b*(1-damp)+a*damp)*.72);
                    dl+=a*.25;dr+=b*.25;
                }
                roomPos=(roomPos+1)%n;
                x[0]=inL*(1-mix)+dl*mix;x[1]=inR*(1-mix)+dr*mix;break;
            }
            case 3:{
                for(int c=0;c<2;c++)for(int k=0;k<8;k++){
                    double v=b0[k]*x[c]+b1[k]*eqX1[c][k]+b2[k]*eqX2[c][k]-a1[k]*eqY1[c][k]-a2[k]*eqY2[c][k];
                    eqX2[c][k]=eqX1[c][k];eqX1[c][k]=x[c];eqY2[c][k]=eqY1[c][k];eqY1[c][k]=v;x[c]=v;
                }break;
            }
            case 4:{
                double lowL=compLow[0],lowR=compLow[1];
                double coef=1-std::exp(-6.283185307179586*120.0/sr);
                lowL+=(inL-lowL)*coef;lowR+=(inR-lowR)*coef;
                compLow[0]=lowL;compLow[1]=lowR;
                double full=std::max(std::abs(inL),std::abs(inR));
                double high=std::max(std::abs(inL-lowL),std::abs(inR-lowR));
                double detector=full*(1-p[52]*.01)+high*p[52]*.01;
                double atk=std::exp(-1.0/(sr*p[49]*.001)),rel=std::exp(-1.0/(sr*p[50]*.001));
                compEnv=(detector>compEnv?atk:rel)*compEnv+(1-(detector>compEnv?atk:rel))*detector;
                double db=20*std::log10(std::max(compEnv,1e-8)),over=std::max(0.0,db-p[47]);
                double reduction=over*(1-1/std::max(1.f,p[48]));double gain=std::pow(10.0,(p[51]-reduction)*.05);
                x[0]*=gain;x[1]*=gain;break;
            }
            case 5:{
                int n=int(chorus[0].size());double rate=.05+9.95*p[53]*.01,depth=p[54]*.01,mix=p[55]*.01,width=p[56]*.01;
                phase[0]+=rate/sr;if(phase[0]>=1)phase[0]-=1;
                double a=std::sin(6.283185307179586*phase[0]),b=std::sin(6.283185307179586*(phase[0]+width*.25));
                chorus[0][chorusPos]=float(inL);chorus[1][chorusPos]=float(inR);
                wetL=read(chorus[0],chorusPos,sr*(.012+.009*depth*a));wetR=read(chorus[1],chorusPos,sr*(.012+.009*depth*b));
                x[0]=inL*(1-mix)+wetL*mix;x[1]=inR*(1-mix)+wetR*mix;chorusPos=(chorusPos+1)%n;break;
            }
            case 6:{
                double rate=.05+4.95*p[57]*.01,depth=.15+.78*p[58]*.01,fb=p[59]*.01,mix=p[60]*.01;
                phase[1]+=rate/sr;if(phase[1]>=1)phase[1]-=1;
                double f=.08+.82*(.5+.5*std::sin(6.283185307179586*phase[1]));
                for(int c=0;c<2;c++){double v=x[c]+phaserState[c][3]*fb;for(int k=0;k<4;k++){double y=-f*v+phaserState[c][k];phaserState[c][k]=v+f*y;v=y;}wetL=c?wetL:v;wetR=c?v:wetR;}
                x[0]=inL*(1-mix)+wetL*mix;x[1]=inR*(1-mix)+wetR*mix;break;
            }
            case 7:{
                int n=int(flange[0].size());double rate=.05+4.95*p[61]*.01,depth=p[62]*.01,fb=p[63]*.01,mix=p[64]*.01;
                phase[2]+=rate/sr;if(phase[2]>=1)phase[2]-=1;
                flange[0][flangePos]=float(inL+flangerFb[0]*fb);flange[1][flangePos]=float(inR+flangerFb[1]*fb);
                wetL=read(flange[0],flangePos,sr*(.001+.008*depth*(.5+.5*std::sin(6.283185307179586*phase[2]))));
                wetR=read(flange[1],flangePos,sr*(.001+.008*depth*(.5+.5*std::sin(6.283185307179586*(phase[2]+.25)))));
                flangerFb[0]=wetL;flangerFb[1]=wetR;x[0]=inL*(1-mix)+wetL*mix;x[1]=inR*(1-mix)+wetR*mix;flangePos=(flangePos+1)%n;break;
            }
            case 8:{ // Dual-head, crossfaded pitch-shift feedback for shimmer.
                int n=int(shimmer[0].size());
                double ratio=std::pow(2.0,p[65]/12.0),window=.09;
                double span=std::min(double(n)*.42,window*std::abs(ratio-1.0)*sr);
                phase[3]+=std::max(.00001,std::abs(ratio-1.0))/(window*sr);
                phase[3]-=std::floor(phase[3]);
                double q=phase[3],w=q<.5?q*2:(1-q)*2;
                double d1=std::max(2.0,2.0+span*q),d2=std::max(2.0,2.0+span*(q<.5?q+.5:q-.5));
                shimmer[0][shimmerPos]=float(inL+held[0]*p[66]*.01);
                shimmer[1][shimmerPos]=float(inR+held[1]*p[66]*.01);
                wetL=read(shimmer[0],shimmerPos,d1)*w+read(shimmer[0],shimmerPos,d2)*(1-w);
                wetR=read(shimmer[1],shimmerPos,d1)*w+read(shimmer[1],shimmerPos,d2)*(1-w);
                held[0]=float(wetL);held[1]=float(wetR);
                double mix=p[67]*.01;x[0]=inL*(1-mix)+wetL*mix;x[1]=inR*(1-mix)+wetR*mix;
                shimmerPos=(shimmerPos+1)%n;break;
            }
            case 9:{
                int n=int(shimmer[0].size());int bits=int(p[68]),step=std::max(1,int(101-p[69]));
                if(hold++%step==0){double q=std::pow(2.0,bits-1);held[0]=float(std::round(inL*q)/q);held[1]=float(std::round(inR*q)/q);}
                double mix=p[70]*.01;x[0]=inL*(1-mix)+held[0]*mix;x[1]=inR*(1-mix)+held[1]*mix;
                shimmer[0][shimmerPos]=float(x[0]);shimmer[1][shimmerPos]=float(x[1]);shimmerPos=(shimmerPos+1)%n;break;
            }
            }
        }
    }
};
}
