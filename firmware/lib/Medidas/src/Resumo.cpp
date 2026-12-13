#include "Resumo.h"

namespace bemtevi {

void Resumo::somar(float t, float u, float p, float l, float v, float r) {
  t_.somar(t);
  u_.somar(u);
  p_.somar(p);
  l_.somar(l);
  v_.somar(v);
  if (!isnan(r) && (isnan(rajada_) || r > rajada_)) rajada_ = r;
  n_++;
}

Resumo::Valores Resumo::fechar() {
  Valores x;
  x.temperatura = t_.valor();
  x.umidade = u_.valor();
  x.pressao = p_.valor();
  x.luz = l_.valor();
  x.vento = v_.valor();
  x.rajada = rajada_;
  x.leituras = n_;
  *this = Resumo();
  return x;
}

}  // namespace bemtevi
