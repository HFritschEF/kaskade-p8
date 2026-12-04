#include "../Source/Params.h"
#include <cstdio>
#include <chrono>
#include <vector>
#include <cmath>
using namespace kaskade;
static std::vector<float> run(const double* vals, std::vector<int> notes, double secs, double sr=48000){
  Engine e(sr); e.setAll(vals); for(int n:notes) e.noteOn(n,1.0);
  int N=(int)(secs*sr); std::vector<float> L(N),R(N); for(int i=0;i<N;i+=128) e.render(L.data()+i,R.data()+i,std::min(128,N-i)); return L;}
static double rmsdb(const std::vector<float>&x,size_t from){double s=0;for(size_t i=from;i<x.size();++i)s+=x[i]*x[i];return 10*log10(s/(x.size()-from)+1e-30);}
static void defaults(double* v){for(auto& d:params())v[d.index]=d.def;}
int main(int argc,char**argv){
  double v[NUM_PARAMS];
  // 1) Pegel je Preset (analog 0, Akkord C-E-G-B), Vergleich mit JS
  for(int i=0;i<numPresets();++i){presetValues(i,v);v[analog]=0;auto x=run(v,(v[mode]>0)?std::vector<int>{48}:std::vector<int>{48,52,55,59},1.5);printf("P %s %.2f\n",presetAt(i).name,rmsdb(x,24000));}
  // 2) Selbstoszillation
  for(double c: {100.,440.,1000.,4000.}){defaults(v);v[analog]=0;v[m1]=0;v[m2]=0;v[res]=1;v[cut]=c;v[feg]=0;v[kbd]=0;auto x=run(v,{60},1);
    std::vector<double> z;for(size_t i=24001;i<x.size();++i)if(x[i-1]<0&&x[i]>=0)z.push_back(i-1+(-x[i-1])/(x[i]-x[i-1]));double f=48000*(z.size()-1)/(z.back()-z.front());printf("SO %.0f %.1f cents %.1f\n",c,f,1200*log2(f/c));}
  // 3) Rechenlast
  for(int o:{2,4,8}){defaults(v);v[os]=o;Engine e(48000);e.setAll(v);for(int n:{48,52,55,59,62,64,67,71})e.noteOn(n,.9);std::vector<float>L(128),R(128);
    auto t0=std::chrono::steady_clock::now();int B=48000*5/128;for(int b=0;b<B;++b)e.render(L.data(),R.data(),128);double dt=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();printf("CPU os%d 8 voices: %.1f%% of one core\n",o,dt/5*100);}
  // 4) Rohdaten für Spektrum
  defaults(v);v[analog]=0;v[os]=4;v[m2]=0;v[cut]=20000;v[res]=0;v[drive]=1;v[slope]=1;v[kbd]=0;v[feg]=0;v[mode]=1;v[vel]=0;v[l2pitch]=0;v[o2freq]=0;
  auto x=run(v,{96},1.2);FILE*f=fopen("/tmp/cpp_saw.raw","wb");fwrite(x.data()+x.size()-32768,4,32768,f);fclose(f);
  // 5) Stabilität: Extremwerte
  defaults(v);v[drive]=12;v[res]=1;v[mfb]=1;v[msub]=1;v[mnoise]=1;v[m2]=1;v[os]=8;auto y=run(v,{36,48,60,72,84,96,40,44},2);bool bad=false;float pk=0;for(float s:y){if(!std::isfinite(s))bad=true;pk=std::max(pk,std::abs(s));}printf("EXTREME finite=%d peak=%.2f\n",!bad,pk);
}
