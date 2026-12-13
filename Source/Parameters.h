#pragma once

namespace reborn {
enum Param { Master,Character,Motion,Space,Texture,Attack,Decay,Sustain,Release,Cutoff,Resonance,
 Start,End,Fade,Transpose,Rate,Depth,Phase,Lag,Sensitivity,Pressure,Bend,Glide,
 Drive,Tilt,Wet,Time,Feedback,Echo,Size,Damping,Room,GranularOn,GrainFreeze,GrainSize,Stretch,GrainPitch,Scatter,Spread,
 EqGain0,EqGain1,EqGain2,EqGain3,EqGain4,EqGain5,EqGain6,EqGain7,
 CompThreshold,CompRatio,CompAttack,CompRelease,CompMakeup,CompSidechain,
 ChorusRate,ChorusDepth,ChorusMix,ChorusWidth,
 PhaserRate,PhaserDepth,PhaserFeedback,PhaserMix,
 FlangerRate,FlangerDepth,FlangerFeedback,FlangerMix,
 ShimmerPitch,ShimmerFeedback,ShimmerMix,
 CrusherBits,CrusherRate,CrusherMix,
 LimiterOn,LimiterThreshold,LimiterRelease,Count };
enum FxId { FxSaturator=0,FxDelay,FxReverb,FxEq,FxCompressor,FxChorus,FxPhaser,FxFlanger,FxShimmer,FxCrusher,FxCount };
struct Spec {const char* name; float min,max,def;};
constexpr Spec specs[]={
 {"Master",-60,12,0},{"Character",0,100,64},{"Motion",0,100,38},{"Space",0,100,52},{"Texture",0,100,26},
 {"Attack",0,5000,24},{"Decay",1,5000,370},{"Sustain",0,100,72},{"Release",1,8000,1160},
 {"Cutoff",30,20000,3810},{"Resonance",0,100,24},{"Start",0,99,0},{"End",1,100,100},
 {"Fade out",0,2000,60},{"Transpose",-36,36,0},{"Rate",.05,20,2},{"Depth",0,100,48},{"Phase",0,360,0},
 {"Lag",0,1000,60},{"Sensitivity",0,100,72},{"Pressure",0,100,48},{"Bend range",1,48,24},
 {"Glide",0,1000,30},{"Saturator drive",0,100,30},{"Saturator tilt",0,100,50},{"Saturator mix",0,100,25},
 {"Delay time",0,100,36},{"Delay feedback",0,100,44},{"Delay mix",0,100,25},
 {"Reverb size",0,100,64},{"Reverb damping",0,100,40},{"Reverb mix",0,100,25},
 {"Granular",0,1,0},{"Freeze",0,1,0},{"Grain size",10,250,80},{"Stretch",25,400,100},
 {"Grain pitch",-24,24,0},{"Random position",0,200,0},{"Stereo spread",0,100,0},
 {"EQ band 1", -12,12,0},{"EQ band 2",-12,12,0},{"EQ band 3",-12,12,0},{"EQ band 4",-12,12,0},
 {"EQ band 5",-12,12,0},{"EQ band 6",-12,12,0},{"EQ band 7",-12,12,0},{"EQ band 8",-12,12,0},
 {"Compressor threshold",-48,0,-18},{"Compressor ratio",1,20,4},{"Compressor attack",.1,100,10},{"Compressor release",10,1000,120},
 {"Compressor makeup",0,24,3},{"Compressor sidechain",0,100,0},
 {"Chorus rate",.05,10,.7},{"Chorus depth",0,100,45},{"Chorus mix",0,100,25},{"Chorus width",0,100,70},
 {"Phaser rate",.05,10,.35},{"Phaser depth",0,100,65},{"Phaser feedback",-95,95,20},{"Phaser mix",0,100,25},
 {"Flanger rate",.05,10,.25},{"Flanger depth",0,100,45},{"Flanger feedback",-95,95,35},{"Flanger mix",0,100,25},
 {"Shimmer pitch",0,12,12},{"Shimmer feedback",0,100,35},{"Shimmer mix",0,100,18},
 {"Crusher bits",4,16,12},{"Crusher rate",1,100,35},{"Crusher mix",0,100,25},
 {"Master limiter",0,1,1},{"Limiter threshold",-12,0,-1},{"Limiter release",10,500,80}};
static_assert(sizeof(specs)/sizeof(Spec)==Count);
}
