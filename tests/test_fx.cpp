// Pruebas nativas de los efectos nuevos:  g++ -O2 -std=c++17 tests/test_fx.cpp -o t2 && ./t2
#include "../Source/DspFx.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
using namespace vox;
static int fails = 0;
#define CHECK(c, ...) do { bool ok=(c); printf("%s ", ok?"[OK]  ":"[FAIL]"); printf(__VA_ARGS__); printf("\n"); if(!ok) fails++; } while(0)
static float rnd(){ return (float)rand()/RAND_MAX*2.f-1.f; }
static double rmsDb(const std::vector<float>& v,size_t a,size_t b){ double s=0; for(size_t i=a;i<b;i++) s+=(double)v[i]*v[i]; return 10*std::log10(s/(b-a)+1e-30); }

int main(){
  const double sr=44100;
  // ---------- FFT: ida y vuelta
  { Fft f; f.prepare(256); float re[256],im[256],o[256]; for(int i=0;i<256;i++){re[i]=rnd();im[i]=0;o[i]=re[i];} f.run(re,im,false); f.run(re,im,true); double e=0; for(int i=0;i<256;i++) e=std::max(e,(double)std::fabs(re[i]/256.f-o[i])); CHECK(e<1e-5,"FFT ida/vuelta error %.2e",e); }
  // ---------- Quitaruido
  { // amount 0: transparente, latencia N
    NoiseRemover nr; nr.prepare(sr); nr.set(0.f,0.5f); std::vector<float> in,out; int N=44100*2; double ph=0;
    for(int i=0;i<N;i++){ ph+=kTwoPi*300.0/sr; float x=0.3f*std::sin((float)ph)+0.1f*rnd(); float l,r; nr.process(x,x,l,r); in.push_back(x); out.push_back(l); }
    int L=nr.latency(); double e=0; for(int i=L+2000;i<N;i++) e=std::max(e,(double)std::fabs(out[i]-in[i-L])); CHECK(e<2e-3,"NR amount 0 transparente, latencia %d, error max %.5f",L,e); }
  { // ruido blanco + "voz" (armonicos con envolvente) : reduccion en pausas, voz intacta
    NoiseRemover nr; nr.prepare(sr); nr.set(0.8f,0.5f); int N=(int)(sr*12); std::vector<float> in,out; double ph=0;
    for(int i=0;i<N;i++){ double t=i/sr; double env=(std::fmod(t,3.0)>1.5 && std::fmod(t,3.0)<2.4)?1.0:0.0; ph+=kTwoPi*180.0/sr; float x=0; for(int h=1;h<=10;h++) x+=std::sin(h*(float)ph)/h; x*=0.25f*(float)env; float n=0.01f*rnd(); float s=x+n; float l,r; nr.process(s,s,l,r); in.push_back(s); out.push_back(l); }
    // pausa: t 9.0..10.5? (ciclo 3 s: voz entre 1.5 y 2.4 s) -> pausa 11.0..11.9 ; voz 10.6..11.4 (ciclo3: 9+1.5=10.5..11.4)
    double nIn=rmsDb(in,(size_t)(sr*9.2),(size_t)(sr*10.3)), nOut=rmsDb(out,(size_t)(sr*9.2)+256,(size_t)(sr*10.3)+256);
    double vIn=rmsDb(in,(size_t)(sr*10.7),(size_t)(sr*11.3)), vOut=rmsDb(out,(size_t)(sr*10.7)+256,(size_t)(sr*11.3)+256);
    CHECK(nIn-nOut>13.0,"NR: ruido de fondo reducido %.1f dB",nIn-nOut);
    CHECK(std::fabs(vIn-vOut)<1.5,"NR: voz conservada (cambio %.2f dB)",vOut-vIn); }
  { // sin ruido (senal limpia) con amount alto: no destruye la senal
    NoiseRemover nr; nr.prepare(sr); nr.set(1.0f,1.0f); int N=(int)(sr*6); std::vector<float> in,out; double ph=0;
    for(int i=0;i<N;i++){ ph+=kTwoPi*250.0/sr; float x=0; for(int h=1;h<=6;h++) x+=std::sin(h*(float)ph)/h; x*=0.25f; float l,r; nr.process(x,x,l,r); in.push_back(x); out.push_back(l); }
    double a=rmsDb(in,(size_t)(sr*4),(size_t)(sr*5.5)), b=rmsDb(out,(size_t)(sr*4)+256,(size_t)(sr*5.5)+256); CHECK(std::fabs(a-b)<1.0,"NR: tono continuo limpio intacto (%.2f dB)",b-a); }
  { // estabilidad / estereo
    NoiseRemover nr; nr.prepare(sr); nr.set(1.0f,1.0f); bool bad=false; float mx=0; for(int i=0;i<(int)(sr*5);i++){ float l,r; nr.process(0.5f*rnd(),0.5f*rnd(),l,r); if(!std::isfinite(l)||!std::isfinite(r)) bad=true; mx=std::max(mx,std::fabs(l)); } CHECK(!bad&&mx<1.5f,"NR estable con ruido fuerte (pico %.2f)",mx); }

  // ---------- R-Vox
  { RVox rv; rv.prepare(sr); rv.set(0.6f,0.0f); double ph=0; std::vector<float> o; // dos niveles: 0.05 y 0.5
    for(int i=0;i<(int)(sr*4);i++){ ph+=kTwoPi*400.0/sr; float a=(i<sr*2)?0.05f:0.5f; float l=a*std::sin((float)ph),r=l; rv.process(l,r); o.push_back(l); }
    double q=rmsDb(o,(size_t)(sr*1.5),(size_t)(sr*2)), h=rmsDb(o,(size_t)(sr*3.5),(size_t)(sr*4)); double inDiff=20*std::log10(0.5/0.05);
    CHECK(h-q<inDiff-4.0,"R-Vox comp: diferencia de nivel 20 dB -> %.1f dB",h-q); }
  { RVox rv; rv.prepare(sr); rv.set(0.0f,0.0f); double ph=0; double e=0; for(int i=0;i<44100;i++){ ph+=kTwoPi*400.0/sr; float x=0.3f*std::sin((float)ph),l=x,r=x; rv.process(l,r); if(i>2000) e=std::max(e,(double)std::fabs(l-x)); } CHECK(e<1e-3,"R-Vox en 0 es transparente (%.5f)",e); }
  { RVox rv; rv.prepare(sr); rv.set(0.0f,0.7f); double ph=0; std::vector<float> o,in; for(int i=0;i<(int)(sr*3);i++){ ph+=kTwoPi*400.0/sr; float a=(i<sr*1.5)?0.0005f*1.0f:0.3f; float n=0.0003f*rnd(); float x=a*std::sin((float)ph)+n,l=x,r=x; rv.process(l,r); o.push_back(l); in.push_back(x);} 
    double dq=rmsDb(in,(size_t)(sr*1),(size_t)(sr*1.4))-rmsDb(o,(size_t)(sr*1),(size_t)(sr*1.4)); double dv=rmsDb(in,(size_t)(sr*2.5),(size_t)(sr*2.9))-rmsDb(o,(size_t)(sr*2.5),(size_t)(sr*2.9));
    CHECK(dq>8.0&&std::fabs(dv)<0.5,"R-Vox gate: bajo nivel -%.1f dB, voz %.2f dB",dq,-dv); }

  // ---------- EQ
  auto gainAt=[&](auto setup,auto proc,float f){ setup(); double ph=0; double mx=0; for(int i=0;i<(int)sr;i++){ ph+=kTwoPi*f/sr; float l=0.2f*std::sin((float)ph),r=l; proc(l,r); if(i>sr*0.5) mx=std::max(mx,(double)std::fabs(l)); } return 20*std::log10(mx/0.2); };
  { Eq4 e; e.prepare(sr); auto st=[&]{ e.prepare(sr); e.set(100.f,6.f,-6.f,5.f); }; auto pr=[&](float&l,float&r){ e.process(l,r); };
    double g50=gainAt(st,pr,40.f), g120=gainAt(st,pr,120.f)  , g320=gainAt(st,pr,320.f), g3k=gainAt(st,pr,3500.f), g10k=gainAt(st,pr,10000.f);
    CHECK(g50<-6.0,"EQ HPF 100 Hz: 40 Hz = %.1f dB",g50);
    CHECK(std::fabs(g320+6.0)<1.0,"EQ mud -6 dB @320: %.2f",g320);
    CHECK(std::fabs(g3k-5.0)<0.8,"EQ presencia +5 @3.5k: %.2f",g3k);
    CHECK(std::fabs(g10k)<1.2,"EQ 10k plano: %.2f",g10k);
    (void)g120; }
  { Eq4 e; e.prepare(sr); auto st=[&]{ e.prepare(sr); e.set(20.f,6.f,0.f,0.f); }; auto pr=[&](float&l,float&r){ e.process(l,r); }; double g=gainAt(st,pr,60.f), g1k=gainAt(st,pr,1000.f); CHECK(g>4.5&&std::fabs(g1k)<0.5,"EQ low shelf +6: 60 Hz %.1f dB, 1 kHz %.2f",g,g1k); }
  // ---------- Air
  { Air a; auto st=[&]{ a.prepare(sr); a.set(1.0f,0.0f); }; auto pr=[&](float&l,float&r){ a.process(l,r); }; double g=gainAt(st,pr,14000.f), g1=gainAt(st,pr,1000.f); CHECK(g>6.0&&std::fabs(g1)<0.3,"Air: 14 kHz +%.1f dB, 1 kHz %.2f dB",g,g1); }
  { Air a; a.prepare(sr); a.set(0.0f,1.0f); double e0=0,e1=0; double ph=0; for(int i=0;i<(int)sr;i++){ ph+=kTwoPi*6000.0/sr; float x=0.2f*std::sin((float)ph),l=x,r=x; a.process(l,r); if(i>sr/2){ e0+=x*x; e1+=l*l; } }
    double lowIn=0,lowOut=0; Air b; b.prepare(sr); b.set(0.0f,1.0f); ph=0; for(int i=0;i<(int)sr;i++){ ph+=kTwoPi*200.0/sr; float x=0.3f*std::sin((float)ph),l=x,r=x; b.process(l,r); if(i>sr/2){ lowIn+=x*x; lowOut+=l*l; } }
    CHECK(std::fabs(10*std::log10(lowOut/lowIn))<0.2 && e1<e0*4.0,"Fresh: graves intactos, agudos con +%.1f dB maximo",10*std::log10(e1/e0)); }
  // ---------- Compresor nuevo
  { Compressor c; c.prepare(sr); c.set(-24.f,4.f,0.f,5.f,100.f,1.f); double ph=0; std::vector<float> o; for(int i=0;i<(int)(sr*3);i++){ ph+=kTwoPi*500.0/sr; float a=(i<sr*1.5)?0.05f:0.6f; float l=a*std::sin((float)ph),r=l; c.process(l,r); o.push_back(l);} 
    double q=rmsDb(o,(size_t)(sr*1.2),(size_t)(sr*1.5)), h=rmsDb(o,(size_t)(sr*2.8),(size_t)(sr*3.0)); CHECK(h-q<21.0-8.0,"Comp: 21.6 dB de rango -> %.1f dB",h-q); }
  { Compressor c; c.prepare(sr); c.set(-24.f,8.f,0.f,5.f,100.f,0.5f); double ph=0; float mx=0; for(int i=0;i<(int)sr;i++){ ph+=kTwoPi*500.0/sr; float l=0.6f*std::sin((float)ph),r=l; c.process(l,r); if(i>sr/2) mx=std::max(mx,l);} 
    Compressor d; d.prepare(sr); d.set(-24.f,8.f,0.f,5.f,100.f,1.0f); float mx2=0; ph=0; for(int i=0;i<(int)sr;i++){ ph+=kTwoPi*500.0/sr; float l=0.6f*std::sin((float)ph),r=l; d.process(l,r); if(i>sr/2) mx2=std::max(mx2,l);} CHECK(mx>mx2+0.03f&&mx<0.6f,"Comp mezcla paralela 50%%: pico %.3f entre %.3f y 0.6",mx,mx2); }
  { // el compresor no distorsiona un seno estable: THD simple (energia fuera de f0)
    Compressor c; c.prepare(sr); c.set(-24.f,4.f,0.f,10.f,100.f,1.f); double ph=0,sc=0,ss=0,sx=0; std::vector<float> o; for(int i=0;i<(int)(sr*2);i++){ ph+=kTwoPi*300.0/sr; float l=0.5f*std::sin((float)ph),r=l; c.process(l,r); o.push_back(l);} 
    for(int i=(int)sr;i<(int)(sr*2);i++){ double p=kTwoPi*300.0*i/sr; sc+=o[i]*std::cos(p); ss+=o[i]*std::sin(p); sx+=(double)o[i]*o[i]; } double fund=2*(sc*sc+ss*ss)/ (sr*sr)*sr; double tot=sx; double thd=std::sqrt(std::max(0.0,tot-fund)/tot);
    CHECK(thd<0.01,"Comp: distorsion en tono estable %.3f%%",thd*100); }
  // ---------- De-esser adaptativo
  { // vocal (armonicos con LP) vs sibilante (ruido HP 6k) a dos niveles
    auto run=[&](bool sib,float level){ DeEsser d; d.prepare(sr); d.set(6000.f,0.7f); Biquad bp; bp.setHighpass(sr,6000.f); Biquad lp; lp.setLowpass(sr,3000.f); double ph=0; double si=0,so=0; int N=(int)(sr*2);
      for(int i=0;i<N;i++){ float x; if(sib) x=level*bp.process(rnd())*2.0f; else { ph+=kTwoPi*200.0/sr; float v=0; for(int h=1;h<=15;h++) v+=std::sin(h*(float)ph)/h; x=level*lp.process(v)*0.5f; } float l=x,r=x; d.process(l,r); if(i>sr){ si+=x*x; so+=l*l; } }
      return 10*std::log10(so/si); };
    double s1=run(true,0.3f), s2=run(true,0.05f), v1=run(false,0.3f), v2=run(false,0.05f);
    CHECK(s1<-3.5&&s2<-3.5,"De-esser: sibilante fuerte %.1f dB, suave %.1f dB",s1,s2);
    CHECK(v1>-0.6&&v2>-0.6,"De-esser: vocal intacta %.2f / %.2f dB",v1,v2); }
  // ---------- Doubler
  { Doubler d; d.prepare(sr); d.set(0.6f,1.0f); std::vector<float> L,R; bool bad=false; double ph=0; for(int i=0;i<(int)(sr*3);i++){ ph+=kTwoPi*220.0/sr; float x=0; for(int h=1;h<=8;h++) x+=std::sin(h*(float)ph)/h; x*=0.25f; float ol,orr; d.process(x,x,1.0f,ol,orr); if(!std::isfinite(ol)||!std::isfinite(orr)) bad=true; L.push_back(ol); R.push_back(orr);} 
    double ll=0,rr=0,lr=0; for(size_t i=(size_t)sr;i<L.size();i++){ ll+=L[i]*L[i]; rr+=R[i]*R[i]; lr+=L[i]*R[i]; } double corr=lr/std::sqrt(ll*rr);
    CHECK(!bad&&corr<0.9&&std::fabs(10*std::log10(ll/rr))<2.0,"Doubler: estable, correlacion L/R %.2f, balance %.2f dB",corr,10*std::log10(ll/rr));
    Doubler m; m.prepare(sr); m.set(0.6f,1.0f); double e=0,eIn=0; ph=0; for(int i=0;i<(int)(sr*2);i++){ ph+=kTwoPi*220.0/sr; float x=0.3f*std::sin((float)ph); float ol,orr; m.process(x,x,0.0f,ol,orr); if(i>sr/2) e=std::max(e,(double)std::fabs(ol-x)); } CHECK(e<1e-5,"Doubler mix 0 transparente (%.6f)",e); }
  // ---------- Limiter nuevo
  { Limiter lm; lm.prepare(sr); float ceil=dbToLin(-1.f); float mx=0; double ph=0; for(int i=0;i<(int)(sr*4);i++){ ph+=kTwoPi*180.0/sr; float a=(i<sr)?0.3f:(i<sr*2?2.5f:(i<sr*3?8.f:0.6f)); float x=a*std::sin((float)ph)+((i%9000==0)?5.f:0.f); float l=x,r=x*0.7f; lm.process(l,r,ceil,true); mx=std::max(mx,std::max(std::fabs(l),std::fabs(r))); }
    CHECK(mx<=ceil+1e-6f,"Limiter: techo garantizado (pico %.5f <= %.5f)",mx,ceil); }
  { Limiter lm; lm.prepare(sr); float ceil=dbToLin(-1.f); double ph=0; std::vector<float> o; for(int i=0;i<(int)(sr*3);i++){ ph+=kTwoPi*100.0/sr; float a=(i<sr)?0.3f:(i<sr*1.2?2.0f:0.3f); float l=a*std::sin((float)ph),r=l; lm.process(l,r,ceil,true); o.push_back(l);} 
    double before=rmsDb(o,(size_t)(sr*0.5),(size_t)(sr*0.9)), after=rmsDb(o,(size_t)(sr*2.8),(size_t)(sr*2.99)); CHECK(std::fabs(before-after)<0.5,"Limiter: recupera ganancia tras el pico (%.2f dB)",after-before);
    // sin distorsion por debajo del techo: salida = entrada retrasada
    Limiter l2; l2.prepare(sr); int L=l2.latency(); double e=0; std::vector<float> in; ph=0; for(int i=0;i<20000;i++){ ph+=kTwoPi*200.0/sr; float x=0.5f*std::sin((float)ph); float l=x,r=x; l2.process(l,r,ceil,true); in.push_back(x); if(i>L+10) e=std::max(e,(double)std::fabs(l-in[i-L])); } CHECK(e<1e-6,"Limiter transparente bajo techo, latencia %d, error %.2e",L,e); }
  { Limiter lm; lm.prepare(sr); int L=lm.latency(); int at=-1; for(int i=0;i<500;i++){ float l=(i==0?0.5f:0.f),r=l; lm.process(l,r,0.9f,true); if(std::fabs(l)>0.25f) at=i; } CHECK(at==L,"Limiter latencia declarada %d == medida %d",L,at); }
  // ---------- Cadena completa: CPU
  { NoiseRemover nr; nr.prepare(sr); nr.set(0.5f,0.5f); RVox rv; rv.prepare(sr); rv.set(0.5f,0.2f); Eq4 eq; eq.prepare(sr); eq.set(80,1,-1,2); Compressor cp; cp.prepare(sr); cp.set(-18,3,2,8,120,1); DeEsser ds; ds.prepare(sr); ds.set(6500,0.5f); Air ar; ar.prepare(sr); ar.set(0.4f,0.3f);
    Doubler db; db.prepare(sr); db.set(0.5f,0.8f); Chorus ch; ch.prepare(sr); ch.set(1.f,4.f); StereoDelay dl; dl.prepare(sr); dl.setTimeMs(300); Reverb rvb; rvb.prepare(sr); rvb.setParams(3.f,40.f); Limiter lm; lm.prepare(sr);
    PitchShifter ps[2]; ps[0].prepare(1242); ps[1].prepare(1242); PitchDetector pdx; pdx.prepare(sr);
    auto t0=std::chrono::steady_clock::now(); int N=(int)(sr*10); bool bad=false; float mx=0; double ph=0; float ratio=1.0f;
    for(int i=0;i<N;i++){ ph+=kTwoPi*220.0/sr; float x=0.25f*std::sin((float)ph)+0.02f*rnd(); float l=x,r=x; nr.process(l,r,l,r); float f0; if(pdx.push(0.5f*(l+r),f0)) ratio=1.0f+0.001f*(f0>0?1:0); l=ps[0].process(l,ratio); r=ps[1].process(r,ratio);
      rv.process(l,r); eq.process(l,r); cp.process(l,r); ds.process(l,r); ar.process(l,r); float a,b; db.process(l,r,0.3f,a,b); l=a;r=b; ch.process(l,r,0.3f,a,b); l=a;r=b; float wl,wr; dl.process(l,r,0.3f,wl,wr); l+=0.2f*wl; r+=0.2f*wr; float vl,vr; rvb.process(l,r,vl,vr); l+=0.2f*vl; r+=0.2f*vr; lm.process(l,r,0.89f,true);
      if(!std::isfinite(l)||!std::isfinite(r)) bad=true; mx=std::max(mx,std::max(std::fabs(l),std::fabs(r))); }
    double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
    CHECK(!bad&&mx<=0.89f+1e-4f,"cadena completa estable (pico %.3f)",mx); printf("      CPU cadena completa: 10 s de audio en %.2f s (~%.1f%% de un nucleo en este equipo)\n",sec,sec*10); }
  printf(fails?"\n%d PRUEBAS FALLARON\n":"\nTODAS LAS PRUEBAS OK\n",fails); return fails?1:0;
}
