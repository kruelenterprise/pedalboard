// Teste do plugin SUSTAIN (VST3) hospedado: mesmo resultado do motor direto. Rodar com -DSUSTAIN_VST3_PATH=/caminho/SUSTAIN.vst3 (ver README do sustain).
#include "Board/PluginHost.h"
#include <cstdio>
using namespace pb;
static float pluck(double t){ if(t<0.1) return 0; double u=t-0.1; return (float)(0.3*std::exp(-u*1.7)*(std::sin(2*M_PI*220*u)+0.5*std::sin(2*M_PI*440*u))/1.5); }
int main(){
  juce::ScopedJuceInitialiser_GUI init; ExternalEffects ext(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("sx.xml"));
  juce::String err; auto found = ext.scan(juce::File(PLUG), err); std::printf("encontrados: %d %s\n", found.size(), err.toRawUTF8()); if (found.isEmpty()) return 1;
  std::printf("nome: %s fabricante: %s instrumento: %d\n", found[0].name.toRawUTF8(), found[0].manufacturerName.toRawUTF8(), (int) found[0].isInstrument);
  auto id = ext.add(found[0], Category::Dynamics); auto ext_p = findEffect(juce::String(id))->make(); if(!ext_p){ std::printf("falha ao criar\n"); return 1; }
  std::printf("parametros expostos: %d\n", ext_p->numParams());
  SustainPedal ref; const double FS=48000; ext_p->prepare(FS,256); ref.prepare(FS,256);
  double maxdiff=0, e1=0, e2=0; std::vector<float> a(256), b(256), a2(256), b2(256);
  for(int blk=0; blk<(int)(5*FS/256); ++blk){ for(int i=0;i<256;++i){ a[i]=a2[i]=pluck((blk*256+i)/FS); } b=a; b2=a2; ext_p->process(a.data(),a2.data(),256); ref.process(b.data(),b2.data(),256);
    for(int i=0;i<256;++i){ maxdiff=std::max(maxdiff,(double)std::fabs(a[i]-b[i])); e1+=a[i]*a[i]; e2+=b[i]*b[i]; } }
  std::printf("RMS plugin %.5f | RMS motor direto %.5f | maior diferenca amostra a amostra %.6f\n", std::sqrt(e1/(5*FS)), std::sqrt(e2/(5*FS)), maxdiff);
  return (std::fabs(std::sqrt(e1)-std::sqrt(e2)) < 0.02*std::sqrt(e2)+1e-6) ? 0 : 2;
}
