#pragma once
#include <cmath>

namespace reborn {
// Periodic solution of lagSeconds * y' + y = waveform(t). Between two
// phases, the difference between the actual output and this solution decays
// exponentially. This also handles a shape/phase change while a key is held.
class LfoCurve {
    static constexpr double circle = 6.2831853071795864769;
    int shape;
    double offset, gain, time, lagCycles;
    double pulseFactor=0, sawFactor=0, sineScale=0, sineShift=0;
public:
    LfoCurve(int shapeIndex,double phaseDegrees,double rate,double depth,double lagMs)
        :shape(shapeIndex),offset(phaseDegrees/360.),gain(depth*.01),
         time(lagMs*.001),lagCycles(time*rate){
        if(lagCycles<=0)return;
        if(shape==0){
            sineShift=circle*lagCycles;
            sineScale=gain/(1+sineShift*sineShift);
        }else if(shape==2){
            sawFactor=2./-std::expm1(-1./lagCycles);
        }else{
            pulseFactor=2./(1+std::exp(-.5/lagCycles));
        }
    }
    static double wrap(double phase){
        return phase-std::floor(phase);
    }
    static double raw(int shape,double x){
        x=wrap(x);
        switch(shape){
            case 0: return std::sin(circle*x);
            case 1: return 1-4*std::abs(x-.5);
            case 2: return 2*x-1;
            default:return x<.5?1.:-1.;
        }
    }
    double at(double phase)const{
        if(lagCycles<=0)return gain*raw(shape,phase+offset);
        const double x=wrap(phase+offset);
        if(shape==0)return sineScale*(std::sin(circle*x)-sineShift*std::cos(circle*x));
        if(shape==2)return gain*(2*x-1-2*lagCycles+sawFactor*std::exp(-x/lagCycles));
        const double direction=x<.5?1.:-1.;
        const double halfPhase=x<.5?x:x-.5;
        const double square=1-pulseFactor*std::exp(-halfPhase/lagCycles);
        if(shape==1)return gain*direction*(4*halfPhase-1-4*lagCycles*square);
        return gain*direction*square;
    }
    double retention(double seconds)const{return time>0?std::exp(-seconds/time):0.;}
};
}
