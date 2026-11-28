// Pruebas nativas del DSP:  g++ -O2 -std=c++17 tests/test_dsp.cpp -o t && ./t
#include "../Source/Dsp.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
using namespace vox;
static int fails = 0;
#define CHECK(c, ...) do { bool ok=(c); printf("%s ", ok?"[OK]  ":"[FAIL]"); printf(__VA_ARGS__); printf("\n"); if(!ok) fails++; } while(0)
static float rnd(){ return (float)rand()/RAND_MAX*2.f-1.f; }

int main(){
  const double sr=44100;
  // 1) Detector de tono: senoidal y voz sintetica (armonicos)
  for(float f : {110.f,150.f,220.f,330.f,440.f}){
    PitchDetector pdx; pdx.prepare(sr); float last=0; 
    for(int i=0;i<44100;i++){ float x=0; for(int h=1;h<=6;h++) x+=std::sin(kTwoPi*f*h*i/sr)/h; x*=0.25f; float f0; if(pdx.push(x,f0)) last=f0; }
    CHECK(std::fabs(last-f)/f<0.01f,"YIN f=%.0f detectado=%.2f",f,last);
  }
  { PitchDetector pdx; pdx.prepare(sr); int voiced=0,n=0; for(int i=0;i<44100;i++){ float f0; if(pdx.push(0.0001f*rnd(),f0)){n++; if(f0>0)voiced++;} } CHECK(voiced==0,"silencio/ruido bajo -> sin tono (%d/%d)",voiced,n); }
  { PitchDetector pdx; pdx.prepare(48000); float last=0; for(int i=0;i<48000;i++){ float f0; if(pdx.push(0.4f*std::sin(kTwoPi*200.f*i/48000.f),f0)) last=f0;} CHECK(std::fabs(last-200)<2,"YIN a 48k: %.2f",last);}
  { PitchDetector pdx; pdx.prepare(96000); float last=0; for(int i=0;i<96000;i++){ float f0; if(pdx.push(0.4f*std::sin(kTwoPi*200.f*i/96000.f),f0)) last=f0;} CHECK(std::fabs(last-200)<2,"YIN a 96k: %.2f",last);}
  // 2) snap
  CHECK(snapToScale(60.4f,0,0)==60.f,"snap cromatico");
  CHECK(snapToScale(61.0f,0,1)==60.f||snapToScale(61.0f,0,1)==62.f,"snap Do mayor 61 -> %.0f",snapToScale(61.0f,0,1));
  CHECK(snapToScale(63.2f,0,2)==63.f,"snap Do menor 63.2 -> %.0f",snapToScale(63.2f,0,2));
  // 3) Pitch shifter + latencia
  { int W=2*(int)std::lround(sr*0.02); PitchShifter ps; ps.prepare(W); int at=-1; for(int i=0;i<W*2;i++){ float y=ps.process(i==0?1.f:0.f,1.f); if(std::fabs(y)>0.5f) at=i; } CHECK(at==W/2,"latencia shifter %d==%d",at,W/2); }
  // 4) Reverb: RT60 medido y nivel
  for(float rt : {1.0f,2.5f,4.11f,8.0f}){
    Reverb rv; rv.prepare(sr); rv.setParams(rt,0.f);
    int N=(int)(sr*(rt*1.6f+1)); std::vector<double> e(N);
    for(int i=0;i<N;i++){ float oL,oR; rv.process(i==0?1.f:0.f,i==0?1.f:0.f,oL,oR); e[i]=(double)oL*oL+(double)oR*oR; }
    // Schroeder
    std::vector<double> s(N); double acc=0; for(int i=N-1;i>=0;i--){acc+=e[i]; s[i]=acc;}
    int i5=-1,i25=-1; for(int i=0;i<N;i++){ double db=10*std::log10(s[i]/s[0]+1e-30); if(i5<0&&db<-5)i5=i; if(i25<0&&db<-25){i25=i;break;} }
    float rt60=(i25-i5)/(float)sr*3.0f;
    CHECK(i25>0 && std::fabs(rt60-rt)/rt<0.35f,"Reverb RT60 pedido=%.2f medido=%.2f (damping acorta agudos)",rt,rt60);
  }
  for(float rt : {0.5f,2.f,4.11f,8.f}){ // nivel con ruido
    Reverb rv; rv.prepare(sr); rv.setParams(rt,0.f); double si=0,so=0; int N=(int)(sr*20);
    for(int i=0;i<N;i++){ float x=0.2f*rnd(),oL,oR; rv.process(x,x,oL,oR); if(i>sr*10){si+=x*x; so+=0.5*(oL*oL+oR*oR);} }
    printf("      nivel reverb rt=%.2f  wet/in RMS = %.2f dB\n",rt,10*std::log10(so/si));
  }
  { Reverb rv; rv.prepare(sr); rv.setParams(4.11f,51.f); int first=-1; for(int i=0;i<20000;i++){ float oL,oR; rv.process(i==0?1.f:0.f,i==0?1.f:0.f,oL,oR); if(first<0&&(std::fabs(oL)+std::fabs(oR))>1e-4f) first=i; } CHECK(first>=(int)(0.051*sr),"pre-delay: primera energia en %d >= %d",first,(int)(0.051*sr)); }
  // 5) Limiter
  { Limiter lm; lm.prepare(sr); float mx=0; float ceil=dbToLin(-1.f); for(int i=0;i<44100;i++){ float x=(i%5000<2500?1.f:3.f)*std::sin(kTwoPi*220.f*i/sr); if(i==20000)x=6.f; float l=x,r=x; lm.process(l,r,ceil,true); mx=std::max(mx,std::fabs(l)); } CHECK(mx<=ceil+1e-5f,"limiter techo %.4f <= %.4f",mx,ceil); }
  { Limiter lm; lm.prepare(sr); float l=0,r=0,mx=0; for(int i=0;i<4410;i++){ l=r=0.3f*std::sin(kTwoPi*220.f*i/sr); lm.process(l,r,0.9f,true); if(i>200) mx=std::max(mx,std::fabs(l)); } CHECK(mx>0.29f,"limiter transparente bajo techo (%.3f)",mx); }
  // 6) Gate
  { Gate g; g.prepare(sr); g.set(-50.f,100.f); float a=0,b=0; for(int i=0;i<44100;i++){ float l=0.001f*std::sin(i*0.1f), r=l; g.process(l,r); if(i>40000) a=std::max(a,std::fabs(l)); }
    for(int i=0;i<44100;i++){ float l=0.3f*std::sin(i*0.1f), r=l; g.process(l,r); if(i>20000) b=std::max(b,std::fabs(l)); }
    CHECK(a<0.0002f && b>0.29f,"gate cierra (%.5f) y abre (%.3f)",a,b); }
  // 7) Compresor
  { Compressor c; c.prepare(sr); c.set(-20.f,4.f,0.f); float mx=0; for(int i=0;i<44100;i++){ float l=0.5f*std::sin(i*0.05f),r=l; c.process(l,r); if(i>30000) mx=std::max(mx,std::fabs(l)); }
    float expectedDb=-20.f+(linToDb(0.5f)+20.f)/4.f; float gotDb=linToDb(mx); CHECK(std::fabs(gotDb-expectedDb)<1.0f,"comp 4:1 salida %.1f dB (esperado ~%.1f)",gotDb,expectedDb); }
  // 8) De-esser: reduce 8k, no toca 300Hz
  { DeEsser d; d.prepare(sr); d.set(6500.f,0.8f); float hi=0,lo=0; for(int i=0;i<44100;i++){ float l=0.3f*std::sin(kTwoPi*8000.f*i/sr),r=l; d.process(l,r); if(i>30000) hi=std::max(hi,std::fabs(l)); }
    d.prepare(sr); d.set(6500.f,0.8f); for(int i=0;i<44100;i++){ float l=0.3f*std::sin(kTwoPi*300.f*i/sr),r=l; d.process(l,r); if(i>30000) lo=std::max(lo,std::fabs(l)); }
    CHECK(hi<0.2f && lo>0.29f,"de-esser 8k=%.3f (<0.3)  300Hz=%.3f (~0.3)",hi,lo); }
  // 9) EQ estable
  { Biquad hp,pk,sh; hp.setHighpass(sr,90.f); pk.setPeaking(sr,350.f,1.f,-4.f); sh.setHighShelf(sr,10000.f,3.f); float mx=0; bool bad=false; for(int i=0;i<44100;i++){ float y=sh.process(pk.process(hp.process(0.3f*std::sin(kTwoPi*50.f*i/sr)))); if(!std::isfinite(y))bad=true; if(i>30000)mx=std::max(mx,std::fabs(y)); } CHECK(!bad && mx<0.15f,"EQ: HPF atenua 50Hz (%.3f)",mx); }
  // 10) Delay: primer eco en el tiempo pedido, estable con fb 0.9
  { StereoDelay dl; dl.prepare(sr); dl.setTimeMs(250.f); for(int i=0;i<44100;i++){ float a,b; dl.process(0,0,0.5f,a,b);} int first=-1; float mx=0; for(int i=0;i<44100*10;i++){ float a,b; dl.process(i==0?1.f:0.f,i==0?1.f:0.f,0.9f,a,b); if(first<0&&std::fabs(a)>0.1f) first=i; mx=std::max(mx,std::max(std::fabs(a),std::fabs(b))); } CHECK(std::fabs(first-0.25*sr)<20 && mx<=1.0f,"delay eco en %d (esperado %d) pico %.2f",first,(int)(0.25*sr),mx); }
  // 11) CPU: cadena completa aproximada, 10 s de audio
  { PitchShifter ps[2]; ps[0].prepare(1764); ps[1].prepare(1764); PitchDetector pdx; pdx.prepare(sr); Gate g; g.prepare(sr); g.set(-55,100); Biquad hp[2],pk[2],sh[2]; for(int c=0;c<2;c++){hp[c].setHighpass(sr,90);pk[c].setPeaking(sr,350,1,-2);sh[c].setHighShelf(sr,10000,2);} Compressor cp; cp.prepare(sr); cp.set(-18,3,3); DeEsser ds; ds.prepare(sr); ds.set(6500,0.4f); TiltLowpass tl[2]; Chorus ch; ch.prepare(sr); ch.set(0.5f,4.0f); StereoDelay dl; dl.prepare(sr); dl.setTimeMs(280); Reverb rv; rv.prepare(sr); rv.setParams(4.11f,51); Limiter lm; lm.prepare(sr);
    auto t0=std::chrono::steady_clock::now(); bool bad=false; float mx=0; int N=(int)(sr*10); float ratio=1.0f;
    for(int i=0;i<N;i++){ float x=0.3f*std::sin(kTwoPi*220.f*i/sr)+0.05f*rnd(); float f0; if(pdx.push(x,f0)) ratio=1.0f+0.001f*(f0>0?1:0);
      float l=ps[0].process(x,ratio), r=ps[1].process(x,ratio); g.process(l,r); l=hp[0].process(l);r=hp[1].process(r);l=sh[0].process(pk[0].process(l));r=sh[1].process(pk[1].process(r)); cp.process(l,r); ds.process(l,r);
      l=saturate(l,0.3f);r=saturate(r,0.3f); l=tl[0].process(l,0.5f); r=tl[1].process(r,0.5f);
      { float cl,cr; ch.process(l,r,0.3f,cl,cr); l=cl; r=cr; } float wl,wr; dl.process(l,r,0.3f,wl,wr); l+=0.15f*wl; r+=0.15f*wr; float vl,vr; rv.process(l,r,vl,vr); l+=0.25f*vl; r+=0.25f*vr; lm.process(l,r,0.89f,true);
      if(!std::isfinite(l)||!std::isfinite(r)) { bad=true; } mx=std::max(mx,std::max(std::fabs(l),std::fabs(r))); }
    double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
    CHECK(!bad && mx<=0.89f+1e-4f,"cadena completa estable, pico %.3f",mx);
    printf("      CPU: 10 s de audio en %.2f s  (~%.1f%% de un nucleo; este equipo es mas rapido que un i5-3330)\n",sec,sec*10.0); }

  // ====== AUTOTUNE ======
  struct Run { float meanF; float stdCents; };
  // mode: 0 clasico, 1 auto, 2 chroma. scaleIdx: 0 mayor, 1 menor, 2 pent.menor, 3 pent.mayor
  auto runTune = [&](auto freqAt, bool on, int mode, int key, int scaleIdx, float retuneMs, float flex, float human, double seconds) -> Run {
    const int W=2*(int)std::lround(sr*0.02);
    vox::AutoTune at; at.prepare(sr,W); at.setParams(on,mode,key,scaleIdx,retuneMs,flex,human,0.0f);
    PitchDetector meas; meas.prepare(sr);
    double ph=0; std::vector<float> f0s; int N=(int)(sr*seconds);
    for(int i=0;i<N;i++){
      double t=i/sr; double f=freqAt(t); ph+=kTwoPi*f/sr; float x=0; for(int h=1;h<=8;h++) x+=std::sin(h*ph)/h; x*=0.25f;
      float oL,oR; at.process(x,x,oL,oR); float d; if(meas.push(oL,d) && i>sr*0.8 && d>0) f0s.push_back(d);
    }
    if(f0s.empty()) return {0,0};
    double m=0; for(float v:f0s) m+=v; m/=f0s.size();
    double c=0; for(float v:f0s){ double cents=1200*std::log2(v/m); c+=cents*cents; } c=std::sqrt(c/f0s.size());
    return {(float)m,(float)c};
  };
  { auto r=runTune([&](double){return 224.0;},true,2,0,0,1.0f,1.0f,0.f,3.0); CHECK(std::fabs(r.meanF-220.0)<1.5,"Chroma 1ms: 224Hz (+31c) -> %.2f Hz (A3=220)",r.meanF); }
  { auto r=runTune([&](double){return 214.0;},true,2,0,0,1.0f,1.0f,0.f,3.0); CHECK(std::fabs(r.meanF-220.0)<1.5,"Chroma: 214Hz (-48c) -> %.2f Hz",r.meanF); }
  { auto r=runTune([&](double){return 229.0;},true,0,0,0,1.0f,1.0f,0.f,3.0); CHECK(std::fabs(r.meanF-220.0)<1.5,"Do mayor: 229Hz (A#) -> %.2f Hz (A, dentro de la escala)",r.meanF); }
  { auto r=runTune([&](double){return 224.0;},true,2,0,0,1.0f,0.5f,0.f,3.0); CHECK(r.meanF>221.0&&r.meanF<223.5,"Flex 50%%: 224Hz -> %.2f Hz (deja parte del error)",r.meanF); }
  { auto r=runTune([&](double){return 224.0;},true,2,0,0,1.0f,0.0f,0.f,3.0); CHECK(std::fabs(r.meanF-224.0)<2.5,"Flex 0%%: 224Hz queda casi igual -> %.2f Hz",r.meanF); }
  { auto r=runTune([&](double){return 224.0;},false,0,0,0,1.0f,1.0f,0.f,3.0); CHECK(std::fabs(r.meanF-224.0)<1.5,"Tune OFF: pasa sin cambio -> %.2f Hz",r.meanF); }
  { auto vib=[&](double t){ return 220.0*std::pow(2.0,0.2*std::sin(kTwoPi*5.0*t)/12.0); };
    auto off=runTune(vib,false,2,0,0,1.0f,1.0f,0.f,4.0); auto hard=runTune(vib,true,2,0,0,1.0f,1.0f,0.f,4.0);
    auto hum=runTune(vib,true,2,0,0,20.0f,1.0f,1.0f,4.0); auto slow=runTune(vib,true,2,0,0,200.0f,1.0f,0.f,4.0);
    CHECK(hard.stdCents<off.stdCents*0.6f,"Vibrato +-20c: sin tune %.1f c | retune 1ms %.1f c | retune 200ms %.1f c | 20ms+Humanize100%% %.1f c",off.stdCents,hard.stdCents,slow.stdCents,hum.stdCents);
    CHECK(hum.stdCents>hard.stdCents+1.0f,"Humanize conserva vibrato (%.1f c > %.1f c)",hum.stdCents,hard.stdCents); }
  { auto r=runTune([&](double){return 440.0*std::pow(2.0,(61.0-69.0+0.4)/12.0);},true,0,2,1,1.0f,1.0f,0.f,3.0); // D menor
    double mid=std::round(69+12*std::log2(r.meanF/440.0)); CHECK(mid==60||mid==62,"D menor: nota 61.4 -> MIDI %.0f (60 o 62)",mid); }
  { auto r=runTune([&](double){return 440.0*std::pow(2.0,(63.0-69.0+0.45)/12.0);},true,0,9,2,1.0f,1.0f,0.f,3.0); // A pent. menor: A C D E G ; nota 63.45 (D#)
    double mid=std::round(69+12*std::log2(r.meanF/440.0)); CHECK(mid==62||mid==64,"A pent. menor: 63.45 -> MIDI %.0f (62=D o 64=E)",mid); }
  { // glissando 220 -> 247 en 2 s
    vox::AutoTune at; at.prepare(sr,2*(int)std::lround(sr*0.02)); at.setParams(true,2,0,0,1.0f,1.0f,0.f,0.f); PitchDetector meas; meas.prepare(sr);
    double ph=0; int offN=0,tot=0; for(int i=0;i<(int)(sr*3);i++){ double t=i/sr; double f=220.0*std::pow(2.0,(std::min(t,2.0)/2.0)*2.0/12.0); ph+=kTwoPi*f/sr; float x=0; for(int h=1;h<=8;h++) x+=std::sin(h*ph)/h; x*=0.25f; float oL,oR; at.process(x,x,oL,oR); float d; if(meas.push(oL,d)&&d>0&&t>0.3){ double m=69+12*std::log2(d/440.0); double dev=std::fabs(m-std::round(m)); tot++; if(dev>0.25) offN++; } }
    CHECK(tot>0 && offN<tot*0.25,"Glissando: %d/%d lecturas fuera de semitono (incluye transiciones)",offN,tot); }
  { // SHIFT
    vox::AutoTune at; at.prepare(sr,1764); at.setParams(true,0,0,0,20.f,0.0f,0.f,-12.0f); PitchDetector meas; meas.prepare(sr); double ph=0; std::vector<float> v;
    for(int i=0;i<(int)(sr*3);i++){ ph+=kTwoPi*220.0/sr; float x=0; for(int h=1;h<=8;h++) x+=std::sin(h*ph)/h; x*=0.25f; float oL,oR; at.process(x,x,oL,oR); float d; if(meas.push(oL,d)&&d>0&&i>sr*1.5) v.push_back(d);} double m=0; for(float f:v)m+=f; m/=std::max<size_t>(1,v.size());
    CHECK(std::fabs(m-110.0)<2.0,"Shift -12 st: 220 -> %.1f Hz (110)",m); }
  { // AUTO: aprende la tonalidad cantando una escala de Do mayor
    vox::AutoTune at; at.prepare(sr,1764); at.setParams(true,1,0,0,1.0f,1.0f,0.f,0.f);
    const int notes[]={60,62,64,65,67,69,71,72,71,69,67,65,64,62,60,64,67,72,67,64}; double ph=0; int idx=0; int cnt=0;
    for(int i=0;i<(int)(sr*14);i++){ double f=440.0*std::pow(2.0,(notes[idx]-69)/12.0); ph+=kTwoPi*f/sr; float x=0; for(int h=1;h<=8;h++) x+=std::sin(h*ph)/h; x*=0.25f; float oL,oR; at.process(x,x,oL,oR); if(++cnt>=(int)(sr*0.4)){cnt=0; idx=(idx+1)%20;} }
    int k=at.detectedKey(), sc=at.detectedScale(); bool same=k>=0; for(int n=0;n<12&&same;n++){ bool a=noteAllowed(n,k,sc==0?1:2), b=noteAllowed(n,0,1); if(a!=b) same=false; }
    CHECK(same,"AUTO detecta tonalidad: key=%d scale=%s (notas = Do mayor / La menor)",k,sc==0?"mayor":"menor");
    // nota fuera de tonalidad (F# ~ 369.99Hz) debe irse a una nota de la escala (F o G)
    PitchDetector meas; meas.prepare(sr); std::vector<float> v; ph=0; for(int i=0;i<(int)(sr*3);i++){ ph+=kTwoPi*369.99/sr; float x=0; for(int h=1;h<=8;h++) x+=std::sin(h*ph)/h; x*=0.25f; float oL,oR; at.process(x,x,oL,oR); float d; if(meas.push(oL,d)&&d>0&&i>sr*1.5) v.push_back(d);} double m=0; for(float f:v)m+=f; m/=std::max<size_t>(1,v.size());
    CHECK(std::fabs(m-349.23)<3.0||std::fabs(m-392.0)<3.0,"AUTO: F# (370Hz) -> %.1f Hz (F=349.2 o G=392.0)",m); }
  { vox::AutoTune at; at.prepare(sr,1764); at.setParams(true,0,0,0,1.0f,1.0f,0.f,0.f); for(int i=0;i<44100;i++){ float oL,oR; at.process(0.02f*rnd(),0.02f*rnd(),oL,oR);} CHECK(at.displayNote()<0,"ruido: sin voz detectada (nota display=%.0f)",at.displayNote()); }
  { vox::AutoTune at; at.prepare(sr,1764); at.setParams(true,2,0,0,1.0f,1.0f,0.f,0.f); double ph=0; for(int i=0;i<44100;i++){ ph+=kTwoPi*224.0/sr; float x=0; for(int h=1;h<=8;h++) x+=std::sin(h*ph)/h; x*=0.25f; float oL,oR; at.process(x,x,oL,oR);} CHECK(at.displayNote()==57.0f,"nota mostrada MIDI %.0f (A3=57)",at.displayNote()); }
  // chorus estable
  { Chorus c; c.prepare(sr); c.set(0.5f,8.0f); float mx=0; bool bad=false; for(int i=0;i<100000;i++){ float l=0.5f*std::sin(i*0.05f),r=l,ol,orr; c.process(l,r,1.0f,ol,orr); if(!std::isfinite(ol)||!std::isfinite(orr)) bad=true; mx=std::max(mx,std::fabs(ol)); } CHECK(!bad&&mx<=0.70f,"chorus estable, pico %.2f",mx); }
  // delay 1 compas a 60 BPM (4 s) cabe en el buffer
  { StereoDelay dl; dl.prepare(sr); dl.setTimeMs(4000.f); for(int i=0;i<44100*2;i++){ float a,b; dl.process(0,0,0.5f,a,b);} int first=-1; for(int i=0;i<44100*5;i++){ float a,b; dl.process(i==0?1.f:0.f,i==0?1.f:0.f,0.5f,a,b); if(first<0&&std::fabs(a)>0.1f) first=i; } CHECK(std::fabs(first-4.0*sr)<50,"delay de 4 s: eco en %d (esperado %d)",first,(int)(4*sr)); }

  printf(fails?"\n%d PRUEBAS FALLARON\n":"\nTODAS LAS PRUEBAS OK\n",fails);
  return fails?1:0;
}
