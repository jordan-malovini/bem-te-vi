/* =====================================================================
   BASE COMUM DA PÁGINA (Ninho, Sabiá Lite, Bem-te-vi, João-de-Barro...)
   Veio da página do João-de-Barro, que segue o padrão do Sabiá.

   Ganchos para cada módulo (em firmware/pagina/*.js ou comum/pagina/guias/*.js):
     registrarGuia(id, {abrir(), estado(e), demo: {...}})
       abrir():   chamada ao entrar na guia
       estado(e): chamada a cada /api/estado (a cada 30 s)
       demo:      campos que entram no /api/estado do modo demonstração
       demoHistorico(params): pontos da série pedida no modo demonstração (ou null)
     aoValidarAjustes(fn)  fn(corpo) devolve texto de erro ou "" antes de salvar
     prepararEstado(fn)    fn(e) arruma o /api/estado antes das guias (o Ninho junta os módulos)
   Campos de Ajustes: qualquer <input|select data-campo="nome_no_json"> é lido
   e preenchido sozinho. Dentro de [data-solto] nada marca "não salvo". data-senha: só vai se preenchido. data-escala="60":
   a tela mostra o valor dividido por 60 (ex.: minutos em horas).
   ===================================================================== */
const $ = id => document.getElementById(id);
const $$ = sel => document.querySelectorAll(sel);
const DEMO = location.protocol === "file:";  // aberto direto do computador: dados de exemplo
// ?embutido: a página aparece dentro do Ninho (Ajustes de cada módulo), só com os Ajustes e sem
// menu. Os pedidos passam pelo Ninho (/m/<n>/...), que põe a senha deste módulo neles.
const EMBUTIDO = new URLSearchParams(location.search).has("embutido");
if (EMBUTIDO) document.documentElement.classList.add("embutido");
// Endereços relativos ("./api/estado"): funcionam direto no módulo e também pelo Ninho em /m/<n>/.
const endereco = caminho => caminho.startsWith("/") ? "." + caminho : caminho;
const CHAVE_SESSAO = MODULO.chave + "_sessao";
const HORA_MINIMA = 1704067200;  // antes disso a placa não tem hora certa
const DIA = 86400;
const app = {estado: null, config: null, sujo: false, pagina: "painel"};
const GUIAS = {};
const validadores = [];
const preparadores = [];
let token = "";
try { token = localStorage.getItem(CHAVE_SESSAO) || ""; } catch (e) {}
if (EMBUTIDO) token = "pelo-ninho";  // o Ninho troca pela senha guardada deste módulo

function registrarGuia(id, def) { GUIAS[id] = def; }
function aoValidarAjustes(fn) { validadores.push(fn); }
function prepararEstado(fn) { preparadores.push(fn); }

function guardarSessao(t) {
  if (EMBUTIDO) return;  // a sessão é a do Ninho
  token = t || "";
  try { t ? localStorage.setItem(CHAVE_SESSAO, t) : localStorage.removeItem(CHAVE_SESSAO); } catch (e) {}
  // Também num cookie: a tela de um módulo dentro do Ninho não manda o cabeçalho X-Token.
  document.cookie = MODULO.chave + "_token=" + encodeURIComponent(token) + "; path=/; SameSite=Strict" + (token ? "" : "; max-age=0");
  $("chipSessao").textContent = token ? "Sair" : "Entrar";
}

async function api(caminho, corpo) {
  if (DEMO) return demoApi(caminho, corpo);
  const opcoes = corpo === undefined ? {} : {method: "POST", headers: {"Content-Type": "application/json"}, body: JSON.stringify(corpo)};
  if (token) opcoes.headers = Object.assign(opcoes.headers || {}, {"X-Token": token});
  const r = await fetch(endereco(caminho), opcoes);
  const dados = await r.json().catch(() => ({}));
  if (r.status === 401) { guardarSessao(""); mostrarEntrar(); }
  if (!r.ok) throw new Error(dados.erro || ("erro " + r.status));
  return dados;
}

function toast(msg) {
  const t = $("toast");
  t.textContent = msg; t.classList.remove("oculto");
  clearTimeout(toast.t); toast.t = setTimeout(() => t.classList.add("oculto"), 2800);
}

function confirmar(titulo, texto, rotulo, acao) {
  $("dlgConfirmarTitulo").textContent = titulo;
  $("dlgConfirmarTexto").textContent = texto;
  $("dlgConfirmarOk").textContent = rotulo;
  $("dlgConfirmarOk").onclick = () => { $("dlgConfirmar").close(); acao(); };
  $("dlgConfirmar").showModal();
}
$("dlgConfirmarNao").onclick = () => $("dlgConfirmar").close();

function conexao(ok) {
  $("chip").className = ok ? "chip" : "chip erro";
  $("chipTexto").textContent = DEMO ? "Demonstração" : ok ? "Conectado" : "Sem conexão";
}

const num = (v, casas = 0) => Number(v).toLocaleString("pt-BR", {minimumFractionDigits: casas, maximumFractionDigits: casas});
const ehComputador = () => window.innerWidth >= 900;
const texto = v => String(v == null ? "" : v).replace(/[&<>"]/g, c => ({"&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;"}[c]));
function ha(segundos) {
  if (segundos < 90) return "agora há pouco";
  const min = Math.round(segundos / 60);
  if (min < 60) return "há " + min + " min";
  const h = Math.round(min / 60);
  return h < 48 ? "há " + h + " h" : "há " + Math.round(h / 24) + " dias";
}
function definir(id, valor, html) { const el = $(id); if (el) el[html ? "innerHTML" : "textContent"] = valor; }

/* ---------------------------------------------------------------------
   Navegação: barra lateral no computador, guias embaixo no celular.
   As guias vêm de MODULO.guias (firmware/pagina/modulo.json); Ajustes é sempre a última.
   --------------------------------------------------------------------- */
const TITULOS = Object.fromEntries(MODULO.guias.map(g => [g.id, g.titulo]).concat([["ajustes", "Ajustes"]]));
function irPara(pagina) {
  if (EMBUTIDO) pagina = "ajustes";
  if (!TITULOS[pagina]) pagina = MODULO.guias[0].id;
  app.pagina = pagina;
  Object.keys(TITULOS).forEach(p => $(p) && $(p).classList.toggle("oculto", p !== pagina));
  $$("[data-pagina]").forEach(a => a.classList.toggle("ativo", a.dataset.pagina === pagina));
  $("tituloPagina").textContent = TITULOS[pagina];
  if (pagina === "ajustes") abrirAjustes();
  else if (GUIAS[pagina] && GUIAS[pagina].abrir) GUIAS[pagina].abrir();
  $("barraSalvar").classList.toggle("oculto", !(app.sujo && pagina === "ajustes"));
  window.scrollTo(0, 0); requestAnimationFrame(() => window.scrollTo(0, 0));
}
if ("scrollRestoration" in history) history.scrollRestoration = "manual";
window.addEventListener("hashchange", () => irPara(location.hash.slice(1)));

$("chipSessao").onclick = () => {
  if (!token) { location.hash = "ajustes"; return; }
  guardarSessao(""); marcarSujo(false); mostrarEntrar(); toast("Este aparelho saiu dos ajustes.");
};

/* ---------------------------------------------------------------------
   Estado (a cada 30 s): a base mostra rede, nuvem e versão; cada guia mostra o seu.
   --------------------------------------------------------------------- */
function mostrarEstadoBase(e) {
  definir("versao", e.versao || "–");
  if (e.nome) definir("local", e.nome + " · " + MODULO.subtitulo);
  const c = e.casa || {};
  const lr = e.lora;  // rádio LoRa (Ajustes > Rádio LoRa), quando o módulo tem
  definir("loraSituacao", !lr ? "–" : lr.ligado ? "funcionando" + (lr.recebidas ? " · " + lr.recebidas + " recebidas" : "") :
    lr.nos_ajustes === false ? "desligado nos ajustes" : "não encontrado (segue sem LoRa)");
  definir("casaStatus", !c.nome ? "não configurado" : c.conectada ? "conectado (" + c.ip + ")" : "\"" + c.nome + "\": sem conexão");
  definir("enderecoCasa", c.conectada ? (c.endereco || "").replace("http://", "") + " · " + c.ip : "–");
  definir("apNome", e.ap_nome || "–");
  const n = e.nuvem;
  if (n) definir("nuvemStatus", !n.ligada ? "desligado" : (n.ultimo ? ha(e.agora - n.ultimo) : "nunca") + (n.erro ? " · " + n.erro : ""));
}

async function atualizar() {
  try {
    const e = await api("/api/estado");
    for (const p of preparadores) { try { p(e); } catch (x) { console.error("preparar", x); } }
    app.estado = e;
    mostrarEstadoBase(e);
    for (const id in GUIAS) if (GUIAS[id].estado) { try { GUIAS[id].estado(e); } catch (x) { console.error(id, x); } }
    conexao(true);
  } catch (e) {
    conexao(false);
  }
}

// O celular sabe a hora certa: acerta o relógio da placa ao abrir a página.
async function acertarHora(comFuso) {
  const corpo = {agora: Math.floor(Date.now() / 1000)};
  if (comFuso) corpo.fuso_min = -new Date().getTimezoneOffset();
  await api("/api/hora", corpo);
}

/* ---------------------------------------------------------------------
   Ajustes: formulário ligado ao /api/config pelos atributos data-campo
   --------------------------------------------------------------------- */
const PADRAO_BASE = {fuso_min: -180, ntp: true, ap_sempre: true, nuvem: false, nuvem_min: 360};
const PADRAO = Object.assign({}, PADRAO_BASE, MODULO.padrao || {});
const campos = () => $$("#formAjustes [data-campo]");

function mostrarEntrar() {
  $("entrar").classList.remove("oculto");
  $("formAjustes").classList.add("oculto");
}

async function abrirAjustes() {
  if (!token) return mostrarEntrar();
  if (app.sujo) return;  // não apaga o que a pessoa está mudando
  try {
    preencherAjustes(await api("/api/config"));
    $("entrar").classList.add("oculto");
    $("formAjustes").classList.remove("oculto");
  } catch (e) {
    if (token) toast(e.message);
  }
}

function preencherAjustes(c, sujo) {
  if (!sujo) app.config = c;
  campos().forEach(el => {
    const k = el.dataset.campo;
    if (el.hasAttribute("data-senha")) { el.value = ""; return; }
    const v = c[k];
    if (el.type === "checkbox") el.checked = !!v;
    else if (el.dataset.escala) el.value = v == null ? "" : Math.round(v / Number(el.dataset.escala) * 10) / 10;
    else el.value = v == null ? "" : String(v);
  });
  for (const id in GUIAS) if (GUIAS[id].preencherAjustes) GUIAS[id].preencherAjustes(c);
  marcarSujo(!!sujo);
}

function lerFormulario() {
  const corpo = {};
  campos().forEach(el => {
    const k = el.dataset.campo;
    if (el.hasAttribute("data-senha")) { if (el.value) corpo[k] = el.value; return; }
    if (el.type === "checkbox") corpo[k] = el.checked;
    else if (el.dataset.escala) corpo[k] = Math.round(Number(el.value) * Number(el.dataset.escala));
    else if (el.type === "number" || el.dataset.tipo === "numero") corpo[k] = Number(el.value);
    else corpo[k] = el.value.trim();
  });
  for (const id in GUIAS) if (GUIAS[id].lerAjustes) Object.assign(corpo, GUIAS[id].lerAjustes());
  return corpo;
}

function marcarSujo(v) {
  app.sujo = v;
  $("barraSalvar").classList.toggle("oculto", !(v && app.pagina === "ajustes"));
}
// data-solto: campos que agem sozinhos (com botão próprio) e não entram no Salvar
$("formAjustes").addEventListener("input", ev => { if (ev.target.type !== "file" && !ev.target.closest("[data-solto]")) marcarSujo(true); });

$("btnEntrar").onclick = async () => {
  try {
    const r = await api("/api/entrar", {senha: $("senha").value});
    guardarSessao(r.token);
    $("senha").value = "";
    $("erroSenha").classList.add("oculto");
    abrirAjustes();
  } catch (e) {
    $("erroSenha").textContent = e.message === "senha errada" ? "Senha errada." : e.message;
    $("erroSenha").classList.remove("oculto");
  }
};
$("senha").addEventListener("keydown", ev => { if (ev.key === "Enter") $("btnEntrar").click(); });
$("btnDescartar").onclick = () => { if (app.config) preencherAjustes(app.config); };

$("btnSalvar").onclick = async () => {
  const invalido = document.querySelector("#formAjustes input:invalid");
  if (invalido) { const g = invalido.closest("details.grupo"); if (g) g.open = true; invalido.focus(); return toast("Há um valor fora da faixa."); }
  const corpo = lerFormulario();
  if (corpo.nuvem && !/^https:\/\//.test(corpo.nuvem_url || "")) return toast("Informe o endereço do Apps Script para usar o Drive.");
  for (const v of validadores) { const erro = v(corpo); if (erro) return toast(erro); }
  const mudouCasa = "casa_nome" in corpo && (corpo.casa_nome !== ((app.config && app.config.casa_nome) || "") || !!corpo.casa_senha);
  try {
    const r = await api("/api/config", corpo);
    if (r.token) guardarSessao(r.token);  // senha nova: este aparelho continua lembrado
    marcarSujo(false);
    toast("Ajustes salvos." + (corpo.senha_wifi ? " A senha nova da rede própria vale na próxima vez que ela ligar." : "") +
      (mudouCasa && corpo.casa_nome ? " Entrando no Wi-Fi; confira em alguns segundos." : ""));
    preencherAjustes(await api("/api/config"));
    atualizar();
  } catch (e) { toast(e.message); }
};

// Botões dos grupos comuns (cada um só existe se o grupo estiver no módulo)
function aoClicar(id, fn) { const el = $(id); if (el) el.onclick = fn; }
aoClicar("btnAcertarHora", async () => {
  try { await acertarHora(true); toast("Hora acertada"); atualizar(); } catch (e) { toast(e.message); }
});
aoClicar("btnEnviarDrive", async () => {
  try { await api("/api/nuvem", {}); toast("Enviando ao Drive… confira em alguns segundos."); setTimeout(atualizar, 8000); }
  catch (e) { toast(e.message); }
});
aoClicar("btnExportar", () => {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([JSON.stringify(lerFormulario(), null, 2)], {type: "application/json"}));
  a.download = MODULO.chave + "-ajustes-" + new Date().toLocaleDateString("sv") + ".json"; a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
});
if ($("arqImportar")) $("arqImportar").addEventListener("change", async ev => {
  const f = ev.target.files[0]; ev.target.value = "";
  if (!f) return;
  try {
    const c = JSON.parse(await f.text());
    if (typeof c !== "object" || !c) throw 0;
    preencherAjustes(Object.assign({}, lerFormulario(), c), true);
    toast("Ajustes importados. Confira e salve.");
  } catch (e) { toast("Arquivo inválido"); }
});
aoClicar("btnPadrao", () => confirmar("Restaurar padrão?",
  "Os ajustes voltam ao padrão de fábrica no formulário (o Wi-Fi e o endereço do Drive ficam). Nada muda até você salvar.",
  "Restaurar", () => { preencherAjustes(Object.assign({}, lerFormulario(), PADRAO), true); toast("Padrão no formulário. Confira e salve."); }));
aoClicar("btnReiniciar", () => confirmar("Reiniciar a placa?", "A página volta em uns 20 segundos. Pela rede própria, conecte de novo no Wi-Fi do " + MODULO.nome + ".",
  "Reiniciar", async () => { try { await api("/api/reiniciar", {}); toast("Reiniciando…"); setTimeout(() => location.reload(), 20000); } catch (e) { toast(e.message); } }));

if ($("arqFirmware")) $("arqFirmware").addEventListener("change", ev => {
  const f = ev.target.files[0]; ev.target.value = "";
  if (!f) return;
  if (/completo/i.test(f.name)) return toast("Use o " + MODULO.firmware_app + ", não o completo");
  confirmar("Atualizar o firmware?", `${f.name} (${Math.round(f.size / 1024)} KB). A placa reinicia no fim.`, "Atualizar", () => {
    const aviso = $("textoFirmware"), dados = new FormData();
    if (DEMO) return toast("No modo demonstração nada é gravado.");
    dados.append("firmware", f, f.name);
    const x = new XMLHttpRequest();
    x.open("POST", endereco("/api/atualizar"));
    x.setRequestHeader("X-Token", token);
    x.upload.onprogress = p => { if (p.lengthComputable) aviso.textContent = `Enviando… ${Math.round(p.loaded * 100 / p.total)} %`; };
    x.onload = () => {
      let r = {};
      try { r = JSON.parse(x.responseText); } catch (e) {}
      if (x.status === 200) { aviso.textContent = "Gravado. Reiniciando… a página volta em uns 20 s."; toast("Firmware atualizado"); setTimeout(() => location.reload(), 20000); }
      else { aviso.textContent = "Não gravou: " + (r.erro || x.status) + ". A versão anterior continua."; toast("A atualização falhou"); }
    };
    x.onerror = () => { aviso.textContent = "A conexão caiu durante o envio. Nada foi trocado: tente de novo."; };
    x.send(dados);
  });
});

/* ---------------------------------------------------------------------
   Modo demonstração: abrir data/index.html direto no navegador, sem placa.
   Qualquer senha entra; nada é gravado.
   --------------------------------------------------------------------- */
const demoConfig = Object.assign({nome: MODULO.nome, casa_nome: "", nuvem_url: ""}, PADRAO);
function demoApi(caminho, corpo) {
  const agora = Math.floor(Date.now() / 1000);
  if (caminho === "/api/estado") {
    const e = {versao: "demonstração", agora, hora_valida: true, nome: demoConfig.nome, ap_nome: MODULO.prefixo_ap + "-" + demoConfig.nome.normalize("NFD").replace(/[^A-Za-z0-9 _-]/g, "").replace(/ /g, "-"),
      casa: {nome: "", conectada: false}, nuvem: {ligada: false}};
    for (const id in GUIAS) if (GUIAS[id].demo) Object.assign(e, typeof GUIAS[id].demo === "function" ? GUIAS[id].demo(agora) : GUIAS[id].demo);
    return Promise.resolve(e);
  }
  if (caminho === "/api/config" && corpo === undefined) return Promise.resolve(Object.assign({}, demoConfig));
  if (caminho === "/api/config") { Object.assign(demoConfig, corpo); delete demoConfig.senha_ajustes; delete demoConfig.senha_wifi; delete demoConfig.casa_senha; }
  if (caminho.startsWith("/api/historico")) {
    for (const id in GUIAS) {
      const r = GUIAS[id].demoHistorico && GUIAS[id].demoHistorico(new URLSearchParams(caminho.split("?")[1]), agora);
      if (r) return Promise.resolve(r);
    }
    return Promise.resolve({pontos: []});
  }
  return Promise.resolve({ok: true, token: "demo"});
}

/* Início: chamado no fim da página, depois de todas as guias se registrarem. */
function iniciarPagina() {
  if (MODULO.guias.length > 4) document.querySelector(".navinferior").classList.add("muitas");
  guardarSessao(token);
  irPara(location.hash.slice(1) || MODULO.guias[0].id);
  (EMBUTIDO ? Promise.resolve() : acertarHora(false).catch(() => {})).then(atualizar);
  setInterval(() => { if (!document.hidden) atualizar(); }, 30000);
}
