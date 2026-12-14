#include "../Source/Engine.h"
#include <fstream>
#include <iostream>
using namespace reborn;
int main(){
 std::ifstream in("Examples/GlassKeys.sfz");
 Engine e;e.prepare(48000);
 e.bank=parse(string(std::istreambuf_iterator<char>(in),{}),[](string name){
    std::ifstream f("Examples/"+name,std::ios::binary);
    f.seekg(44);Sample s;short x;
    while(f.read((char*)&x,2))s.l.push_back(x/32768.f);
    if(s.l.size()!=88200)throw std::runtime_error(name);
    return s;
 });
 if(e.bank.samples.size()!=2 || e.bank.samples[0].sourceName!="Soft.wav" || e.bank.samples[1].sourceName!="Bright.wav")return 1;
 float l[512],r[512];
 for(int k=0;k<2;k++){
    e.reset();e.on(60,k?.95f:.35f);double sum=0,peak=0;
    for(int j=0;j<90;j++){e.render(l,r,512);for(float x:l){sum+=x*x;peak=std::max(peak,std::abs(double(x)));}}
    std::cout<<e.region<<" rms "<<sqrt(sum/46080)<<" peak "<<peak<<std::endl;
    if(e.region!=k||sum<1||peak>=1)return 1;
 }
}
