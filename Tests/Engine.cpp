#include "../Source/Engine.h"
#include <iostream>
using namespace reborn;
int main(){
 Engine e;e.prepare(48000);
 int reads=0;
 e.bank=parse("<control> default_path=wav/\n<global> volume=-3 <group> lokey=C4 hikey=D4 <region> sample=Felt A.wav hivel=80 <region> sample=Felt A.wav lovel=81 loop_mode=loop_continuous loop_start=1 loop_end=60",[&](string f){
    if(f!="wav/Felt A.wav")throw std::runtime_error(f);
    reads++;Sample s;for(int i=0;i<200;i++)s.l.push_back(std::sin(i*.1));return s;});
 if(reads!=1||e.bank.zones.size()!=2||e.bank.zones[1].lo!=60||e.bank.zones[1].hi!=62)return 1;
 float l[257],r[257];e.on(63,1);e.render(l,r,257);for(float x:l)if(x)return 2;
 e.on(60,1);e.render(l,r,257);if(e.region!=1||e.voice[0].key<0)return 3;
 double sum=0;for(float x:l)sum+=std::abs(x);if(!(sum>1))return 4;
 e.pedal(true);e.off(60);if(e.voice[0].released)return 5;
 e.pedal(false);for(int i=0;i<300;i++)e.render(l,r,257);if(e.voice[0].key>=0)return 6;
 for(int m=0;m<5;m++){
    e.reset();e.bank=demo(m);e.cfg.reverse=m%2;e.cfg.loop=true;e.cfg.filter=m%4;e.cfg.fx[1]=true;
    e.cfg.p[Resonance]=100;e.cfg.p[Cutoff]=20000;
    for(int n=36;n<100;n++)e.on(n,.9f);
    for(int i=0;i<180;i++){e.render(l,r,257);for(float x:r)if(!std::isfinite(x)||std::abs(x)>1)return 7;}
 }
 std::cout<<"Engine OK\n";
}
