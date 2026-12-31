// DRAINUS: puente entre el motor y la logica YYC de 64 bits traducida a C (work/logica/gen, tools/recomp/x64c.py).
// No contiene nada del juego: los nombres y las tablas se leen del ejecutable del usuario al arrancar.
// Formatos del juego (GameMaker 2.3+, x86-64):
//   RValue 16 bytes {valor 8, flags 4, tipo 4}; texto {char* @0, refs @8, longitud @0xc (bit 31: no se libera)}
//   array {refs @0x88, datos RValue* @0x90, duenno @0x98, longitud @0xa4}; objeto {vtable @0, clase @0x7c, id @0xb4}
//   vtable[1] y vtable[2] (objeto, variable) -> RValue*; variables del juego: 100000 + casilla; integradas: < 10000
// En PC (64 bits) la memoria del juego vive por debajo de 4 GB; en la Vita los punteros ya son de 32 bits.
#include "runtime.h"
#include "yyc.h"
#include "gfx.h"
#include "reloj.h"
#include <algorithm>
#include <cmath>
#include <csetjmp>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <malloc.h>
#ifdef __vita__
#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
#endif
#ifndef __vita__
#define WIN32_LEAN_AND_MEAN
#undef NOMINMAX
#define NOMINMAX
#include <windows.h>
#undef min
#undef max
#endif
extern "C" {
#include "x64rt.h"
extern const disp_t g_disp[]; extern const unsigned g_ndisp;
#ifdef __vita__
static cpu_t t_cpu;   // en la Vita la logica lo tiene en r9 (llama() lo pone al entrar y repone el del motor al salir)
#else
__thread cpu_t t_cpu;
#endif
}
namespace vs {
std::string gYycExe; bool gYycPerf = false; double gYycLentoUs = 0; bool gYycSinAtajos = false, gYycSinGolpes = false;
bool gInicial = true; std::string gSteamVer; bool gDirecta = false;
double momoNowUs() { return relojUs(); }
static Game* G = nullptr; static bool gOn = false;
static std::unordered_set<std::string> gWarned;
static void warn1(const std::string& k) { if (gWarned.insert(k).second) logf("[yyc] %s\n", k.c_str()); }
static inline char* P(uint32_t a) { return (char*)PTR(a); }

// Lectura del ejecutable en bloques grandes y con reintentos: con fread la Vita leia de 1 KB en 1 KB (15 s al arrancar)
static size_t leeExe(uint32_t pos, void* d, size_t n) {
#ifdef __vita__
    size_t t = 0;
    for (int intento = 0; intento < 6 && t < n; intento++) {
        const SceUID f = sceIoOpen(gYycExe.c_str(), SCE_O_RDONLY, 0);
        if (f >= 0) { if (sceIoLseek(f, (SceOff)(pos + t), SCE_SEEK_SET) >= 0) while (t < n) { const int k = sceIoRead(f, (char*)d + t, (SceSize)std::min<size_t>(n - t, 1u << 20)); if (k <= 0) { logf("[yyc] lectura cortada en %u: %x\n", (unsigned)(pos + t), k); if (!k) intento = 99; break; } t += (size_t)k; } sceIoClose(f); }
        else logf("[yyc] no se abre el ejecutable: %x\n", f);
        if (t < n) sceKernelDelayThread(200000);
    }
    return t;
#else
    FILE* f = fopen(gYycExe.c_str(), "rb"); if (!f) return 0; fseek(f, (long)pos, SEEK_SET); const size_t t = fread(d, 1, n, f); fclose(f); return t;
#endif
}

// ---- direcciones del ejecutable (build 10363188)
#define VARTAB 0x3012750u
#define NVARTAB 3833
#define FUNTAB 0x3028eb0u
#define NFUNTAB 172
#define GMLTAB 0x30323b0u   // {nombre, funcion, &{nombre, id}} de 24 bytes
#define NGML 2125
#define INITAB 0x25639f0u   // constructores estaticos: los del juego solo crean textos fijos
#define NINI 734
#define FIN_JUEGO 0x2217000u
#define PILA_YY (IMG + 0x30d2dc0u)   // {anterior, nombre, linea}
#define DUENNO (IMG + 0x30d2dd8u)
#define PGLOBAL (IMG + 0x30d2f58u)

// ---- memoria del juego
#ifdef __vita__
static const uint32_t ARENA_SIZE = 40u << 20, PILA_SIZE = 1u << 20;
#else
static const uint32_t ARENA_SIZE = 256u << 20, PILA_SIZE = 8u << 20;
#endif
static uint32_t ARENA, gPilaTope, gHeapTop; static std::vector<uint32_t> gFree[26];
static uint32_t galloc(uint32_t n) {   // potencias de dos; cabecera de 16 bytes con la clase
    uint32_t sz = 32; int k = 0; while (sz < n + 16) { sz <<= 1; k++; }
    uint32_t p;
    if (!gFree[k].empty()) { p = gFree[k].back(); gFree[k].pop_back(); }
    else { p = gHeapTop; gHeapTop += sz; if (gHeapTop > ARENA + ARENA_SIZE) { logf("[yyc] monton del juego lleno\n"); x64_trap(30); } }
    S32(p, (uint32_t)k); S32(p + 4, 0xA110C8EDu); memset(P(p + 16), 0, sz - 16); return p + 16;
}
static void gfree(uint32_t a) {
    if (a < ARENA + 16 || a >= ARENA + ARENA_SIZE) return;
    if (L32(a - 12) != 0xA110C8EDu) { warn1("liberacion doble o invalida"); return; }
    S32(a - 12, 0xF4EEF4EEu); gFree[L32(a - 16)].push_back(a - 16);
}
static uint32_t gcap(uint32_t a) { return (32u << L32(a - 16)) - 16; }
static std::string gstr(uint32_t a) { return a ? std::string(P(a)) : std::string(); }
static std::string cadena() {   // pila de llamadas del juego, con lineas
    std::string s; uint32_t q = (uint32_t)L64(PILA_YY); for (int k = 0; q && k < 12; k++) { s += (k ? " < " : "") + gstr((uint32_t)L64(q + 8)) + ":" + std::to_string(L32(q + 16)); q = (uint32_t)L64(q); }
    return s;
}

// ---- RValue
enum { K_REAL = 0, K_STRING = 1, K_ARRAY = 2, K_PTR = 3, K_UNDEF = 5, K_OBJ = 6, K_INT32 = 7, K_INT64 = 10, K_BOOL = 13, K_UNSET = 0xffffff };
enum { A_REF = 0x88, A_DAT = 0x90, A_DUE = 0x98, A_LEN = 0xa4, A_TAM = 0xa8 };
static inline uint32_t rkind(uint32_t p) { return L32(p + 12) & 0xffffffu; }
static inline void rfresh(uint32_t p) { S64(p, 0); S32(p + 8, 0); S32(p + 12, K_UNDEF); }
static inline void rraw(uint32_t p, double d) { memcpy(P(p), &d, 8); S32(p + 8, 0); S32(p + 12, K_REAL); }
static void rfree(uint32_t p);
static std::vector<uint32_t> gMuertos;   // arrays sin duennos: se liberan al acabar el evento, por si se vuelven a tomar
static void arrSuelta(uint32_t a) { int r = (int)L32(a + A_REF) - 1; S32(a + A_REF, (uint32_t)r); if (r == 0) gMuertos.push_back(a); }
static void entierra() {
    while (!gMuertos.empty()) {
        uint32_t a = gMuertos.back(); gMuertos.pop_back(); if (L32(a - 12) != 0xA110C8EDu || (int)L32(a + A_REF) > 0) continue;
        uint32_t n = L32(a + A_LEN), d = (uint32_t)L64(a + A_DAT); for (uint32_t k = 0; k < n; k++) rfree(d + 16 * k);
        gfree(d); gfree(a);
    }
}
static void strSuelta(uint32_t b) { uint32_t r = L32(b + 8) - 1; S32(b + 8, r); if ((int)r <= 0) { if ((int)L32(b + 12) > 0) gfree((uint32_t)L64(b)); gfree(b); } }
static void rfree(uint32_t p) {
    uint32_t k = rkind(p), b = (uint32_t)L64(p);
    if (k == K_STRING && b) strSuelta(b); else if (k == K_ARRAY && b) arrSuelta(b);
    rfresh(p);
}
static void rrawStr(uint32_t p, const char* s, size_t n) {
    uint32_t d = galloc((uint32_t)n + 1); memcpy(P(d), s, n); S8(d + (uint32_t)n, 0);
    uint32_t b = galloc(16); S64(b, d); S32(b + 8, 1); S32(b + 12, (uint32_t)n);
    if (!n) S32(b + 12, 1);   // longitud 0 no liberaria las letras
    S64(p, b); S32(p + 8, 0); S32(p + 12, K_STRING);
}
static void rrawStr(uint32_t p, const std::string& s) { rrawStr(p, s.c_str(), strlen(s.c_str())); }
bool logrosTituloAbierto(); void logrosTituloAbrir(); void logrosTituloPaso(int dx, int dy, bool cerrar);   // logros.cpp
static void rretain(uint32_t s) { uint32_t k = rkind(s), b = (uint32_t)L64(s); if (!b) return; if (k == K_STRING) S32(b + 8, L32(b + 8) + 1); else if (k == K_ARRAY) S32(b + A_REF, L32(b + A_REF) + 1); }
static void rcopy(uint32_t d, uint32_t s, bool libre = true) { if (d == s) return; rretain(s); uint64_t a = L64(s), b = L64(s + 8); if (libre) rfree(d); S64(d, a); S64(d + 8, b); }
static double rreal(uint32_t p) {
    switch (rkind(p)) {
    case K_REAL: case K_BOOL: return LD(p);
    case K_INT32: return (int32_t)L32(p);
    case K_INT64: return (double)(int64_t)L64(p);
    case K_PTR: case K_OBJ: return (double)L32(p);
    case K_STRING: return L64(p) ? atof(P((uint32_t)L64((uint32_t)L64(p)))) : 0;
    case K_UNDEF: case K_UNSET: warn1("valor sin definir usado como numero en " + cadena()); return 0;
    default: warn1("tipo " + std::to_string(rkind(p)) + " usado como numero en " + cadena()); return 0;
    }
}
static const char* cstr(uint32_t p) { uint32_t b = (uint32_t)L64(p); return b && L64(b) ? P((uint32_t)L64(b)) : ""; }
static std::string rstr(uint32_t p) {
    uint32_t k = rkind(p);
    if (k == K_STRING) return cstr(p);
    if (k == K_UNDEF || k == K_UNSET) return "undefined";
    if (k == K_INT64) return std::to_string((long long)L64(p));
    if (k == K_ARRAY) { std::string s = "[ "; uint32_t a = (uint32_t)L64(p), n = a ? L32(a + A_LEN) : 0; for (uint32_t i = 0; i < n && i < 64; i++) s += (i ? "," : "") + rstr((uint32_t)L64(a + A_DAT) + 16 * i); return s + " ]"; }
    return Value(rreal(p)).toString();
}
static Value toValue(uint32_t p) {
    switch (rkind(p)) {
    case K_REAL: return Value(LD(p));
    case K_STRING: return Value::str(cstr(p));
    case K_UNDEF: case K_UNSET: return Value::undef();
    case K_ARRAY: {   // de una dimension: una sola fila
        Value v = Value::newArr(); uint32_t a = (uint32_t)L64(p); if (!a) return v;
        uint32_t n = L32(a + A_LEN), d = (uint32_t)L64(a + A_DAT); v.a->rows.resize(1); v.a->rows[0].reserve(n); for (uint32_t k = 0; k < n; k++) v.a->rows[0].push_back(toValue(d + 16 * k));
        return v; }
    default: return Value(rreal(p));
    }
}
static uint32_t newArr() { uint32_t a = galloc(A_TAM); S32(a + A_REF, 1); S64(a + A_DUE, L64(DUENNO)); return a; }
// Un array que sale por variable_instance_get se presta sin copiarlo: con este duenno, quien escriba en el mientras lo tengan dos lo copia antes
static const uint64_t PRESTADO = 1;
static inline void presta(uint32_t p) { if (rkind(p) == K_ARRAY && L64(p)) S64((uint32_t)L64(p) + A_DUE, PRESTADO); }
static uint32_t arrLval(uint32_t v, int idx) {
    if (idx < 0) { warn1("indice de array negativo en " + cadena()); idx = 0; }
    uint32_t a = (uint32_t)L64(v);
    if (rkind(v) != K_ARRAY || !a) { rfree(v); a = newArr(); S64(v, a); S32(v + 12, K_ARRAY); }
    else if (L64(a + A_DUE) != L64(DUENNO) && L32(a + A_REF) != 1) {   // copia al escribir
        uint32_t n = L32(a + A_LEN), d = (uint32_t)L64(a + A_DAT), b = newArr(), nd = n ? galloc(16 * n) : 0;
        for (uint32_t j = 0; j < n; j++) { rretain(d + 16 * j); memcpy(P(nd + 16 * j), P(d + 16 * j), 16); }
        if (L64(a + A_DUE) == PRESTADO) for (uint32_t j = 0; j < n; j++) presta(d + 16 * j);   // sus filas siguen compartidas: tambien se copian al escribir
        S64(b + A_DAT, nd); S32(b + A_LEN, n); arrSuelta(a); S64(v, b); a = b;
    }
    uint32_t n = L32(a + A_LEN), d = (uint32_t)L64(a + A_DAT);
    if ((uint32_t)idx >= n) {
        if (!d || gcap(d) < 16u * (idx + 1)) { uint32_t nd = galloc(16 * (idx + 1)); if (d) { memcpy(P(nd), P(d), 16 * n); gfree(d); } d = nd; S64(a + A_DAT, d); }
        for (uint32_t j = n; j <= (uint32_t)idx; j++) rraw(d + 16 * j, 0);
        S32(a + A_LEN, idx + 1);
    }
    return d + 16 * idx;
}
static uint32_t gZero;
static uint32_t arrGet(uint32_t v, int idx) {
    uint32_t a = (uint32_t)L64(v); if (rkind(v) != K_ARRAY || !a) { if (idx == 0) return v; warn1("lectura con indice de algo que no es un array en " + cadena()); return gZero; }
    if (idx < 0 || (uint32_t)idx >= L32(a + A_LEN)) { warn1("lectura fuera del array en " + cadena()); return gZero; }
    return (uint32_t)L64(a + A_DAT) + 16 * idx;
}
static void fromValue(uint32_t p, const Value& v) {   // sin liberar lo anterior
    if (v.isReal()) rraw(p, v.r);
    else if (v.isStr()) rrawStr(p, v.sref());
    else if (v.isUndef()) rfresh(p);
    else {
        rfresh(p); S64(p, newArr()); S32(p + 12, K_ARRAY); auto& r = v.a->rows;
        if (r.size() == 1) for (size_t j = r[0].size(); j-- > 0;) fromValue(arrLval(p, (int)j), r[0][j]);
        else for (size_t i = r.size(); i-- > 0;) { uint32_t f = arrLval(p, (int)i); for (size_t j = r[i].size(); j-- > 0;) fromValue(arrLval(f, (int)j), r[i][j]); }
    }
}

// ---- instancias: bloque del juego + casillas en el orden compacto de su objeto
#define MAGIC_REF 0x0ff80000u
static uint32_t gVtable, gGlobalBlk; static std::vector<uint32_t> gGlobalSlots, gOrphan; static std::vector<std::string> gVarName;
struct Lay { std::vector<uint16_t> pos; uint32_t n = 0; };
static std::vector<Lay> gLay; static std::vector<Instance*> gHost{nullptr}; static std::vector<uint32_t> gHostFree;
static inline Lay& layOf(const Instance* i) { size_t o = (size_t)(i->obj + 1); if (o >= gLay.size()) gLay.resize(o + 64); return gLay[o]; }
enum { O_HOST = 0x18, O_CLASE = 0x7c, O_FLAG = 0xb0, O_ID = 0xb4, O_CASI = 0xe0, O_OBJ = 0xe8, O_NCAS = 0xec, O_TAM = 0xf0 };   // O_CASI..: copia de yyslots.data(), obj + 1 y cuantas, para llegar a una variable sin pasar por la instancia
static inline Instance* hostOf(uint32_t g) { if (!g || g == gGlobalBlk) return nullptr; uint32_t k = L32(g + O_HOST); return k < gHost.size() ? gHost[k] : nullptr; }
void yycTablas(Game&) {}
static inline void ponCasillas(Instance* i) { S64(i->yy + O_CASI, (uint64_t)(uintptr_t)i->yyslots.data()); S32(i->yy + O_OBJ, (uint32_t)(i->obj + 1)); S32(i->yy + O_NCAS, (uint32_t)i->yyslots.size()); }
void yycAttach(Game&, Instance* i) {
    if (i->yy) return;
    uint32_t b = galloc(O_TAM), k; S64(b, gVtable); S32(b + O_CLASE, 1); S32(b + O_ID, (uint32_t)i->id);
    if (!gHostFree.empty()) { k = gHostFree.back(); gHostFree.pop_back(); gHost[k] = i; } else { k = (uint32_t)gHost.size(); gHost.push_back(i); }
    S32(b + O_HOST, k); i->yy = b; ponCasillas(i);
}
void yycDetach(Game&, Instance* i) {
    for (uint32_t a : i->yyslots) if (a) { rfree(a); gfree(a); }
    i->yyslots.clear();
    if (i->yy) { uint32_t k = L32(i->yy + O_HOST); gHost[k] = nullptr; gHostFree.push_back(k); S32(i->yy + O_HOST, 0); S32(i->yy + O_OBJ, 0); gfree(i->yy); i->yy = 0; }
}
static uint32_t guestOf(Instance* i) { if (!i) return 0; if (!i->yy) yycAttach(*G, i); return i->yy; }
static uint32_t newSlot() { uint32_t q = galloc(16); S32(q + 12, K_UNDEF); return q; }
static uint32_t varRef(uint32_t o, uint32_t slot) {
    if (slot >= gVarName.size()) { warn1("variable " + std::to_string(slot) + " fuera de rango en " + cadena()); slot = 0; }
    std::vector<uint32_t>* v;
    if (o == gGlobalBlk) v = &gGlobalSlots;
    else if (Instance* i = hostOf(o)) {
        Lay& L = layOf(i); if (slot >= L.pos.size()) L.pos.resize(slot + 64, 0);
        uint32_t p = L.pos[slot]; if (!p) p = L.pos[slot] = (uint16_t)++L.n;
        auto& s = i->yyslots; if (p > s.size()) { s.resize(L.n, 0); if (i->yy) ponCasillas(i); }
        if (!s[p - 1]) s[p - 1] = newSlot();
        return s[p - 1];
    } else { warn1("variable " + gVarName[slot] + " de una instancia inexistente en " + cadena()); v = &gOrphan; }
    if (slot >= v->size()) v->resize(slot + 64, 0);
    if (!(*v)[slot]) (*v)[slot] = newSlot();
    return (*v)[slot];
}
static inline uint32_t varRapida(uint32_t o, uint32_t slot) {   // la variable ya existe: lo de siempre
    if (o == gGlobalBlk) { if (slot < gGlobalSlots.size()) if (const uint32_t a = gGlobalSlots[slot]) return a; }
    else if (o) { const uint32_t ob = L32(o + O_OBJ); if (ob && ob < gLay.size()) { const Lay& L = gLay[ob]; if (slot < L.pos.size()) { const uint32_t p = L.pos[slot]; if (p && p <= L32(o + O_NCAS)) if (const uint32_t a = ((const uint32_t*)(uintptr_t)L64(o + O_CASI))[p - 1]) return a; } } }
    return varRef(o, slot);
}
static uint32_t slotPeek(const Instance* i, uint32_t s) { const Lay& L = layOf(i); uint32_t p = s < L.pos.size() ? L.pos[s] : 0; return p && p <= i->yyslots.size() ? i->yyslots[p - 1] : 0; }
static uint64_t f_ref(uint64_t o, uint64_t id, uint64_t, uint64_t, uint32_t) { return varRef((uint32_t)o, (uint32_t)id - 100000u); }

// ---- llamadas a la logica
struct Cx { Instance *self, *other; }; static std::vector<Cx> gCtx;
static jmp_buf gSalida; static uint32_t gFalloDir; static int gDepth = 0; static uint32_t gSp = 0; static const char* gLast = "";
struct GmlFn { std::string nombre; fn_t fn; uint32_t rva; uint8_t clase = 0; };   // clase: 1 guion, 2 evento corriente, 3 Draw que solo dibuja la propia imagen
int puntoEnObjeto(Game& g, const Instance* self, int t, double px, double py, bool prec, bool notme);   // runtime.cpp
extern "C" const uint32_t g_solodib[];   // gen/dibuja.c (work/solodib.py)
 static std::vector<GmlFn> gFn; static std::unordered_map<std::string, int> gFnByName;
static fn_t buscaFn(uint32_t rva) { int a = 0, b = (int)g_ndisp - 1; while (a <= b) { int m = (a + b) / 2; if (g_disp[m].rva == rva) return g_disp[m].fn; if (g_disp[m].rva < rva) a = m + 1; else b = m - 1; } return nullptr; }
extern "C" fn_t x64_dispatch(uint64_t t) { if ((uint32_t)t == MAGIC_REF) return f_ref; if (fn_t f = buscaFn((uint32_t)t - IMG)) return f; logf("[yyc] llamada a una direccion desconocida %llx\n", (unsigned long long)t); x64_trap((uint32_t)t); }
extern "C" void x64_trap(uint32_t d) { gFalloDir = d; if (gDepth) longjmp(gSalida, 12); logf("[yyc] fallo %x fuera de la logica\n", d); abort(); }
extern "C" void x64_div128(uint64_t, uint64_t, uint64_t, uint64_t* q, uint64_t* r) { warn1("division de 128 bits"); *q = *r = 0; }
extern "C" void CPUID(uint64_t* a, uint64_t* b, uint64_t* c, uint64_t* d) { *a = *b = *c = *d = 0; }
extern "C" uint64_t RDTSC(void) { return (uint64_t)(relojUs() * 1000); }
extern "C" void esa_missing_import(const char* n) { warn1(std::string("importacion ") + n); }
static uint32_t gTeb; extern "C" uint32_t x64_teb(void) { return gTeb; }
static std::unordered_map<int, std::pair<double, int>> gPerfFn; static double gPeorUs = 0; static int gPeorFn = -1;
static uint64_t llama(fn_t f, uint64_t a, uint64_t b, uint64_t c, uint64_t d, const uint64_t* pila, int np) {   // entra en la logica desde el motor
    if (gDepth >= 48) { warn1("demasiadas llamadas anidadas en " + cadena()); return 0; }
    const uint32_t sp0 = gSp; const uint64_t yy0 = L64(PILA_YY), du0 = L64(DUENNO);
    uint32_t sp = ((gDepth ? sp0 - 0x200u : gPilaTope) - 0x100u) & ~15u; for (int k = 0; k < np; k++) S64(sp + 0x20 + 8 * k, pila[k]);
    static size_t ev, cx; uint64_t r = 0;
#ifdef __vita__
    cpu_t* volatile r9motor = g_cpu; g_cpu = &t_cpu;
#endif
    if (!gDepth) {
        ev = G->evStack.size(); cx = gCtx.size();
        if (setjmp(gSalida)) {
            logf("[yyc] FALLO (%x) en %s; ultima %s\n", gFalloDir, cadena().c_str(), gLast);
            gDepth = 0; gSp = 0; G->evStack.resize(ev); gCtx.resize(cx); S64(PILA_YY, 0);
#ifdef __vita__
            g_cpu = r9motor;
#endif
            return 0;
        }
    }
    gDepth++; r = f(a, b, c, d, sp - 8); gDepth--;
    gSp = sp0; S64(PILA_YY, yy0); S64(DUENNO, du0); if (!gDepth) entierra();
#ifdef __vita__
    g_cpu = r9motor;
#endif
    return r;
}
struct Sp { uint32_t a; Sp(uint32_t sp) : a(gSp) { gSp = sp; } ~Sp() { gSp = a; } };
static void retD(double d) { X0.q[0] = X0.q[1] = 0; X0.fd[0] = d; }
static void retF(float f) { X0.q[0] = X0.q[1] = 0; X0.f[0] = f; }
#ifdef __vita__
struct Mues { uint32_t nom, lin, n; }; static Mues gMues[2048]; static volatile uint32_t gMuesTot = 0;
static int hiloLineas(SceSize, void*) {
    for (;;) {
        sceKernelDelayThread(150); gMuesTot = gMuesTot + 1; const uint32_t q = L32(PILA_YY); uint32_t nom = 0, lin = 0; if (q) { nom = L32(q + 8); lin = L32(q + 16); }
        for (uint32_t h = (nom * 31 + lin) * 2654435761u >> 21, k = 0; k < 64; k++, h = (h + 1) & 2047) { Mues& m = gMues[h]; if (!m.n || (m.nom == nom && m.lin == lin)) { m.nom = nom; m.lin = lin; m.n++; break; } }
    }
}
#endif
// Con yycperfil a 3 se mide cada funcion nativa (tiempo con lo que llama dentro)
struct NatPerf { double us = 0; int n = 0; }; static std::map<uint32_t, NatPerf> gNPerf; static bool gMideNat = false;
struct NatMide { uint32_t r; double t; NatMide(uint32_t q) : r(gMideNat ? q : 0), t(gMideNat ? momoNowUs() : 0) {} ~NatMide() { if (r) { auto& p = gNPerf[r]; const double dt = momoNowUs() - t; p.us += dt; p.n++; static int nl = 0; if (dt > 8000 && nl < 200) { nl++; logf("[lenta] nativa %x %.1f ms\n", (unsigned)r, dt / 1000); } } } };
#define NAT(rva) static inline uint64_t M_##rva(uint64_t, uint64_t, uint64_t, uint64_t, uint32_t); \
    extern "C" uint64_t N_##rva(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, uint32_t rsp) { if (__builtin_expect(!gMideNat, 1)) return M_##rva(rcx, rdx, r8, r9, rsp); NatMide m(0x##rva); return M_##rva(rcx, rdx, r8, r9, rsp); } \
    static inline uint64_t M_##rva([[maybe_unused]] uint64_t rcx, [[maybe_unused]] uint64_t rdx, [[maybe_unused]] uint64_t r8, [[maybe_unused]] uint64_t r9, [[maybe_unused]] uint32_t rsp)
#define A5 (rsp + 0x28)   // argumentos quinto en adelante: A5, A5 + 8...
#define u32(v) ((uint32_t)(v))

// ---- valores
NAT(2228a30) { retD(rreal(u32(rcx))); return 0; }
NAT(2228340) { uint32_t p = u32(rcx), k = rkind(p); return k == K_INT32 || k == K_INT64 ? L32(p) : CVTT32(rreal(p)); }
NAT(22284c0) { uint32_t p = u32(rcx), k = rkind(p); return k == K_INT64 ? L64(p) : k == K_INT32 ? (uint64_t)(int64_t)(int32_t)L32(p) : CVTT64(rreal(p)); }
NAT(2226fa0) { uint32_t p = u32(rcx), k = rkind(p); return k == K_UNDEF || k == K_UNSET ? 0 : k == K_OBJ ? L64(p) != 0 : rreal(p) > 0.5; }
NAT(224d760) {
    uint32_t a = u32(rcx), b = u32(rdx), ka = rkind(a), kb = rkind(b); double eps = X2.fd[0]; int r;
    if (ka == K_STRING && kb == K_STRING) { int s = strcmp(cstr(a), cstr(b)); r = s < 0 ? -1 : s > 0; }
    else if (ka == K_UNDEF && kb == K_UNDEF) r = 0;
    else if (ka == K_ARRAY && kb == K_ARRAY) r = L64(a) == L64(b) ? 0 : -2;
    else if (ka == K_STRING || kb == K_STRING || ka == K_UNDEF || kb == K_UNDEF || ka == K_ARRAY || kb == K_ARRAY) r = -2;
    else { double d = rreal(a) - rreal(b); r = std::fabs(d) <= eps ? 0 : d < 0 ? -1 : 1; }
    return u32(r);
}
NAT(2224d60) { uint32_t d = u32(rcx), s = u32(rdx); rretain(s); S64(d, L64(s)); return 0; }   // el tipo ya lo puso quien llama
NAT(2226c60) { return arrLval(u32(rcx), (int)rdx); }
NAT(222a590) { gfree(u32(rcx)); return 0; }
NAT(225c9e0) { gfree(u32(rcx)); return 0; }
NAT(2242b50) { std::string s = gstr(u32(rdx)); rfree(u32(rcx)); rrawStr(u32(rcx), s); return rcx; }
NAT(2242c90) { const char *a = rcx ? P(u32(rcx)) : "", *b = rdx ? P(u32(rdx)) : ""; size_t n = strlen(a), m = strlen(b); uint32_t d = galloc((uint32_t)(n + m + 1)); memcpy(P(d), a, n); memcpy(P(d + (uint32_t)n), b, m + 1); return d; }
NAT(222a3b0) { return galloc(u32(rcx)); }
NAT(222a3d0) { uint32_t p = u32(rcx); int k = (int)rreal(p); std::string s = rstr(u32(rdx)), r; while (k-- > 0) r += s; rfree(p); rrawStr(p, r); return 0; }
NAT(2229370) {   // valor -> texto: (char** actual, char** base, int* tamano, RValue*)
    uint32_t pc = u32(rcx), pb = u32(rdx), pn = u32(r8); std::string s = rstr(u32(r9)); uint32_t cur = (uint32_t)L64(pc), base = (uint32_t)L64(pb), used = cur - base, need = used + (uint32_t)s.size() + 1;
    if (need > L32(pn)) { uint32_t nb = galloc(need * 2); memcpy(P(nb), P(base), used); gfree(base); S64(pb, nb); S32(pn, need * 2); cur = nb + used; }
    memcpy(P(cur), s.c_str(), s.size() + 1); S64(pc, cur + (uint32_t)s.size()); return 0;
}
NAT(251ca80) { memmove(P(u32(rcx)), P(u32(rdx)), u32(r8)); return rcx; }
NAT(25218f0) { strcat(P(u32(rcx)), P(u32(rdx))); return rcx; }
NAT(25219b0) { retD(std::fmod(X0.fd[0], X1.fd[0])); return 0; }
NAT(2242bd0) { warn1("error del juego: " + gstr(u32(rcx)) + " en " + cadena()); return 0; }
NAT(228ec50) { static std::unordered_set<std::string> ya; std::string t = rstr(u32(rcx)); if (ya.size() < 300 && ya.insert(t).second) logf("[juego] %s\n", t.c_str()); return 0; }
NAT(251ad40) { return g_rax; }
NAT(251ad14) { return 0; }
NAT(251af18) { uint32_t p = u32(rcx); if (!L32(p)) S32(p, 0xffffffffu); return 0; }   // variables estaticas de C++
NAT(251aeb8) { S32(u32(rcx), 0x80000000u); return 0; }
NAT(2258b70) { return 0; }
NAT(225afe0) { return 0; }
// ---- arrays
NAT(2252ce0) { uint32_t a = u32(rcx); S32(a + A_REF, L32(a + A_REF) + 1); return 0; }
NAT(2252cb0) { arrSuelta(u32(rcx)); return L32(u32(rcx) + A_REF); }
NAT(2252cd0) { return L32(u32(rcx) + A_LEN); }
NAT(2252cc0) { return (uint32_t)L64(u32(rcx) + A_DAT) + 16 * u32(rdx); }
NAT(2252cf0) { uint32_t a = u32(rcx); if (!L64(a + A_DUE)) S64(a + A_DUE, L64(DUENNO)); return 0; }
NAT(223cc30) { return 0; }
NAT(2256ac0) { return 0; }
NAT(2240580) { return 0; }
NAT(22404d0) { return 0; }

// ---- variables
int builtinVarByName(const std::string& n);
static std::vector<std::string> gBName; static std::vector<int> gBv; static std::unordered_map<std::string, int> gSlotByName;
#define SIN_IDX ((int)0x80000000)
static std::string nombreVar(int id) { if (id >= 100000) return id - 100000 < (int)gVarName.size() ? gVarName[id - 100000] : "?"; return id >= 0 && id < (int)gBName.size() ? gBName[id] : "?"; }
int gVistaSurf = -1;   // view_surface_id[0]: la escena se copia ahi (fn_draw.cpp)
static void getVar(Instance* i, uint32_t gi, int id, int idx, uint32_t out) {   // out sin liberar
    if (id >= 10000) { uint32_t s = varRapida(gi, (uint32_t)(id - 100000)); if (idx != SIN_IDX) s = arrGet(s, idx); rcopy(out, s, false); return; }
    int bv = id >= 0 && id < (int)gBv.size() ? gBv[id] : 0;
    if (i && idx == SIN_IDX && (bv == BV_X || bv == BV_Y)) { rraw(out, bv == BV_X ? i->x : i->y); return; }
    if (i && idx == SIN_IDX && bv >= BV_BBOX_LEFT && bv <= BV_BBOX_BOTTOM && BV_BBOX_BOTTOM - BV_BBOX_LEFT == 3) { double l, t, r, b; G->bbox(i, l, t, r, b); rraw(out, bv == BV_BBOX_LEFT ? l : bv == BV_BBOX_RIGHT ? r : bv == BV_BBOX_TOP ? t : b); return; }
    if (bv) { Value v; if (!G->getBuiltin(bv, i, idx == SIN_IDX ? -1 : idx, v)) v = Value(0.0); fromValue(out, v); return; }
    std::string n = nombreVar(id); double r = 0;
    if (n == "view_camera") r = idx == SIN_IDX ? 0 : idx;
    else if (n == "view_surface_id") r = gVistaSurf;
    else if (n == "os_type" || n == "display_aa" || n == "os_device" || n == "debug_mode") r = 0;
    else if (n == "room_last") r = (double)G->d.rooms.size() - 1;
    else if (n == "sprite_xoffset" || n == "sprite_yoffset") { const RSprite* s = i && i->sprite >= 0 && i->sprite < (int)G->sprites.size() ? &G->sprites[i->sprite] : nullptr; r = !s ? 0 : n == "sprite_xoffset" ? s->ox * i->xscale : s->oy * i->yscale; }
    else warn1("variable integrada no soportada: " + n + " en " + cadena());
    rraw(out, r);
}
static void setVar(Instance* i, uint32_t gi, int id, int idx, uint32_t in) {
    if (id >= 10000) { uint32_t s = varRapida(gi, (uint32_t)(id - 100000)); if (idx != SIN_IDX) s = arrLval(s, idx); rcopy(s, in); return; }
    int bv = id >= 0 && id < (int)gBv.size() ? gBv[id] : 0;
    if (!bv && nombreVar(id) == "view_surface_id") { gVistaSurf = (int)rreal(in); return; }
    if (!bv) { warn1("escritura no soportada: " + nombreVar(id) + " en " + cadena()); return; }
    G->setBuiltin(bv, i, idx == SIN_IDX ? -1 : idx, toValue(in));
}
static void targets(int t, std::vector<Instance*>& o) {
    o.clear();
    if (t == -1) { if (!gCtx.empty() && gCtx.back().self) o.push_back(gCtx.back().self); }
    else if (t == -2) { if (!gCtx.empty() && gCtx.back().other) o.push_back(gCtx.back().other); }
    else if (t == -3) { for (auto& p : G->insts) if (p->alive) o.push_back(p.get()); }
    else if (t >= 100000) { if (Instance* i = G->findInstance(t)) o.push_back(i); }
    else if (t >= 0 && t < (int)G->d.objects.size()) for (Instance* p : G->instancesOf(t)) if (p->alive) o.push_back(p);
}
static Instance* primero(int t) {
    if (t == -1) return gCtx.empty() ? nullptr : gCtx.back().self;
    if (t == -2) return gCtx.empty() ? nullptr : gCtx.back().other;
    if (t == -3) { for (auto& p : G->insts) if (p->alive) return p.get(); return nullptr; }
    if (t >= 100000) return G->findInstance(t);
    if (t >= 0 && t < (int)G->d.objects.size()) for (Instance* p : G->instancesOf(t)) if (p->alive) return p;
    return nullptr;
}
static uint64_t getT(int t, int id, int idx, uint32_t out) {
    rfresh(out); if (t == -5) { getVar(nullptr, gGlobalBlk, id, idx, out); return 1; }
    if (Instance* i = primero(t)) { getVar(i, guestOf(i), id, idx, out); return 1; }
    warn1("lectura de " + nombreVar(id) + " sin instancia (" + (t >= 0 && t < (int)G->d.objects.size() ? G->d.objects[t].name : std::to_string(t)) + ") en " + cadena()); rraw(out, 0); return 0;
}
static uint64_t setT(int t, int id, int idx, uint32_t in) {
    if (t == -5) { setVar(nullptr, gGlobalBlk, id, idx, in); return 1; }
    if (t == -1 || t == -2 || t >= 100000) { if (Instance* i = primero(t)) setVar(i, guestOf(i), id, idx, in); return 1; }
    std::vector<Instance*> v; targets(t, v); for (Instance* i : v) setVar(i, guestOf(i), id, idx, in); return 1;
}
static uint64_t getO(uint32_t o, int id, int idx, uint32_t out) { rfresh(out); getVar(hostOf(o), o, id, idx, out); return 1; }
static uint64_t setO(uint32_t o, int id, int idx, uint32_t in) { setVar(hostOf(o), o, id, idx, in); return 1; }
static uint64_t getR(uint32_t r, int id, int idx, uint32_t out) { return rkind(r) == K_OBJ ? getO((uint32_t)L64(r), id, idx, out) : getT((int)rreal(r), id, idx, out); }
static uint64_t setR(uint32_t r, int id, int idx, uint32_t in) { return rkind(r) == K_OBJ ? setO((uint32_t)L64(r), id, idx, in) : setT((int)rreal(r), id, idx, in); }
NAT(224e880) { return getO(u32(rcx), (int)rdx, (int)r8, u32(r9)); }
NAT(224f920) { return setO(u32(rcx), (int)rdx, (int)r8, u32(r9)); }
NAT(224ff90) { return getT((int)rcx, (int)rdx, (int)r8, u32(r9)); }
NAT(2243390) { return getT((int)rcx, (int)rdx, (int)r8, u32(r9)); }
NAT(224f670) { return setT((int)rcx, (int)rdx, (int)r8, u32(r9)); }
NAT(22507d0) { return setT((int)rcx, (int)rdx, (int)r8, u32(r9)); }
NAT(224fe00) { return getR(u32(rcx), (int)rdx, (int)r8, u32(r9)); }
NAT(224fb30) { return getR(u32(rcx), (int)rdx, (int)r8, u32(r9)); }
NAT(224f5a0) { return setR(u32(rcx), (int)rdx, (int)r8, u32(r9)); }
NAT(2250710) { return setR(u32(rcx), (int)rdx, (int)r8, u32(r9)); }
NAT(224fc00) { int t = (int)rcx; return t == -5 ? gGlobalBlk : guestOf(primero(t)); }
NAT(224e670) { rfresh(u32(r9)); getVar(hostOf(u32(rcx)), u32(rcx), (int)rdx, (int)r8, u32(r9)); return 1; }
NAT(224f570) { setVar(hostOf(u32(rcx)), u32(rcx), (int)rdx, (int)r8, u32(r9)); return 1; }

// ---- with
NAT(2243600) {   // (it, &self, &other, RValue* objetivo) -> cuantas
    uint32_t it = u32(rcx), ps = u32(rdx), po = u32(r8), t = u32(r9); uint32_t os = (uint32_t)L64(ps), oo = (uint32_t)L64(po);
    S64(it, os); S64(it + 8, oo); S64(it + 16, 0); S64(it + 24, 0); std::vector<uint32_t> v;
    if (rkind(t) == K_OBJ) v.push_back((uint32_t)L64(t));
    else { int n = (int)rreal(t); if (n == -1) v.push_back(os); else if (n == -2) v.push_back(oo); else if (n == -5) v.push_back(gGlobalBlk); else { std::vector<Instance*> w; targets(n, w); for (Instance* i : w) v.push_back(guestOf(i)); } }
    if (v.empty()) return 0;
    uint32_t n = (uint32_t)v.size(), l = galloc(8 * (n + 1)); S64(l, 0); for (uint32_t k = 0; k < n; k++) S64(l + 8 * (n - k), v[k]);
    S64(it + 16, l); S64(it + 24, l + 8 * n); S64(ps, v[0]); S64(po, os); return n;
}
NAT(2243c80) {
    uint32_t it = u32(rcx), ps = u32(rdx); if (!L64(it + 16)) return 0;
    for (;;) { uint32_t q = (uint32_t)L64(it + 24) - 8; S64(it + 24, q); uint32_t g = (uint32_t)L64(q); if (!g) return 0; Instance* h = hostOf(g); if (h && h->alive) { S64(ps, g); return 1; } }
}
NAT(2243340) { uint32_t it = u32(rcx); if (L64(it + 16)) { gfree((uint32_t)L64(it + 16)); S64(it + 16, 0); } S64(u32(rdx), L64(it)); S64(u32(r8), L64(it + 8)); return 0; }

// ---- funciones integradas
static BuiltinFn findBuiltin(const std::string& n) {
    auto& reg = builtinRegistry(); auto it = reg.find(n); if (it != reg.end()) return it->second;
    std::string a = n; size_t p; if ((p = a.find("colour")) != std::string::npos) a.replace(p, 6, "color"); else if ((p = a.find("color")) != std::string::npos) a.replace(p, 5, "colour");
    it = reg.find(a); return it != reg.end() ? it->second : nullptr;
}
static std::vector<std::string> gLName; static std::vector<BuiltinFn> gLFn; static std::vector<int> gLKind;
static std::unordered_map<std::string, std::pair<double, int>> gBPerf;
static Value callB(const char* n, BuiltinFn f, Instance* s, Instance* o, std::vector<Value>& a) {
    gLast = n; if (!f) { warn1(std::string("falta la funcion integrada ") + n + " en " + cadena()); return Value(0.0); }
    static const char* lf = getenv("YYC_LOGFN"); Ctx cx{s, o ? o : s}; gCtx.push_back({s, o});
    const bool medB = gYycPerf && gYycLentoUs >= 2; const double t0 = medB ? momoNowUs() : 0;
    if (a.capacity() < a.size() + 8) a.reserve(a.size() + 8);   // las integradas pueden mirar argumentos opcionales
    Value r = f(*G, cx, a.data(), (int)a.size()); gCtx.pop_back();
    if (medB) { auto& q = gBPerf[n]; const double dt = momoNowUs() - t0; q.first += dt; q.second++; static int nl = 0; if (dt > 8000 && nl < 200) { nl++; logf("[lenta] f%d %s %.1f ms\n", G->frame, n, dt / 1000); } }
    static const int lfF = getenv("YYC_LOGF") ? atoi(getenv("YYC_LOGF")) : -1; if (lf && (lfF < 0 || G->frame == lfF) && strstr((std::string(",") + lf + ",").c_str(), (std::string(",") + n + ",").c_str())) { std::string t; for (auto& v : a) t += v.toString() + ", "; logf("[fn] f%d %s(%s) = %s  en %s\n", G->frame, n, t.c_str(), r.toString().c_str(), cadena().c_str()); }
    return r;
}
static Value porNombre(const std::string& n, const std::vector<Value>& a) {   // variable_instance_*
    const bool ex = n.find("exists") != std::string::npos; if (a.size() < 2) return Value(0.0);
    std::string nm = a[1].toString(); auto it = gSlotByName.find(nm); const int t = a[0].ival(); Instance* in = t == -5 ? nullptr : primero(t); const uint32_t o = t == -5 ? gGlobalBlk : guestOf(in);
    if (!o) return ex ? Value(0.0) : Value::undef();
    if (ex) {
        if (it == gSlotByName.end()) return Value(in && builtinVarByName(nm) ? 1.0 : 0.0);
        uint32_t s = !in ? ((size_t)it->second < gGlobalSlots.size() ? gGlobalSlots[it->second] : 0) : slotPeek(in, it->second); return Value(s && rkind(s) != K_UNDEF ? 1.0 : 0.0);
    }
    const bool lee = n.find("_get") != std::string::npos;
    if (it == gSlotByName.end()) {
        if (int bv = in ? builtinVarByName(nm) : 0) { Value v; if (lee) G->getBuiltin(bv, in, -1, v); else if (a.size() > 2) G->setBuiltin(bv, in, -1, a[2]); return v; }
        if (lee) { warn1("variable por nombre desconocida: " + nm + " en " + cadena()); return Value::undef(); }
        gVarName.push_back(nm); it = gSlotByName.emplace(nm, (int)gVarName.size() - 1).first;
    }
    uint32_t s = varRef(o, it->second); if (lee) return toValue(s);
    if (a.size() > 2) { rfree(s); fromValue(s, a[2]); } return Value(0.0);
}
static std::vector<Value> gPool[64]; static int gNivel = 0; struct Nivel { Nivel() { gNivel++; } ~Nivel() { gNivel--; } };
static inline bool esNum(uint32_t p) { const uint32_t k = rkind(p); return k == K_REAL || k == K_BOOL || k == K_INT32 || k == K_INT64; }
static inline void rnum(uint32_t res, double v) { const uint32_t k = rkind(res); if (k == K_STRING || k == K_ARRAY) rfree(res); rraw(res, v); }
static void letraA(uint32_t res, const char* c, size_t n) {   // una letra: se comparten todas, sin pedir memoria cada vez
    static std::vector<uint32_t> fija(65536); if (n > 3) { rfree(res); rrawStr(res, c, n); return; }
    const uint8_t* u = (const uint8_t*)c; const uint32_t k = !n ? 0 : n == 1 ? u[0] : n == 2 ? ((u[0] & 31u) << 6 | (u[1] & 63u)) : ((u[0] & 15u) << 12 | (u[1] & 63u) << 6 | (u[2] & 63u));
    uint32_t& b = fija[k]; if (!b) { const uint32_t t = newSlot(); rrawStr(t, c, n); b = (uint32_t)L64(t); gfree(t); }
    if (n && memcmp(P((uint32_t)L64(b)), c, n)) { rfree(res); rrawStr(res, c, n); return; }
    S32(b + 8, L32(b + 8) + 1); rfree(res); S64(res, b); S32(res + 8, 0); S32(res + 12, K_STRING);
}
static int largoDe(uint32_t b) {   // letras de un texto; se retiene como en letraDe
    struct Rec { uint32_t b = 0; int n = 0; }; static Rec m[8]; static int sig = 0;
    if (!b || !L64(b)) return 0; for (Rec& q : m) if (q.b == b) return q.n;
    Rec& r = m[sig]; sig = (sig + 1) & 7; S32(b + 8, L32(b + 8) + 1); if (r.b) strSuelta(r.b); r.b = b; return r.n = (int)u8len(P((uint32_t)L64(b)));
}
static double posDe(const char* sub, const char* c) {   // string_pos: como fn_momo.cpp, sin copiar los textos
    const char* q = strstr(c, sub); if (!q) return 0; int n = 1; for (; c < q; c++) if (((uint8_t)*c & 0xC0) != 0x80) n++; return n;
}
// Letra i (desde 1) de un texto, recordando por donde iba: el juego recorre los textos letra a letra preguntando por la posicion.
// El texto recordado se retiene, asi que su memoria no se reutiliza mientras este aqui.
static void letraDe(uint32_t res, uint32_t b, int i) {
    struct Rec { uint32_t b = 0; int i = 0; const char* c = nullptr; }; static Rec m[4]; static int sig = 0;
    if (!b || !L64(b)) { letraA(res, "", 0); return; }
    const char* c0 = P((uint32_t)L64(b)); if (i < 1) { letraA(res, c0, 0); return; }
    Rec* r = nullptr; for (Rec& q : m) if (q.b == b) r = &q;
    if (!r) { r = &m[sig]; sig = (sig + 1) & 3; S32(b + 8, L32(b + 8) + 1); if (r->b) strSuelta(r->b); r->b = b; r->i = 1; r->c = c0; }
    if (i < r->i) { r->i = 1; r->c = c0; }
    const char* c = r->c; int k = r->i; while (k < i && *c) { c++; while (((uint8_t)*c & 0xC0) == 0x80) c++; k++; }
    r->c = c; r->i = k; size_t n = 0; if (*c) { n = 1; while (((uint8_t)c[n] & 0xC0) == 0x80) n++; }
    letraA(res, c, n);
}
static uint64_t legado(uint32_t self, uint32_t other, uint32_t res, int argc, int id, uint32_t args, uint32_t rsp) {
    Sp sp_(rsp); auto arg = [&](int k) { return (uint32_t)L64(args + 8 * k); };
    if (id >= 100000 && id < 100000 + (int)gFn.size()) { uint64_t p[2] = {(uint64_t)(uint32_t)argc, args}; (void)p; return gFn[id - 100000].fn ? llama(gFn[id - 100000].fn, self, other, res, (uint64_t)(uint32_t)argc, p + 1, 1) : res; }
    if (id < 0 || id >= (int)gLName.size()) { warn1("funcion integrada desconocida " + std::to_string(id) + " en " + cadena()); return res; }
    switch (gLKind[id]) {
    case 1: { uint32_t v = arg(0), a = (uint32_t)L64(v); double n = rkind(v) == K_ARRAY && a ? L32(a + A_LEN) : 0; rfree(res); rraw(res, n); return res; }
    case 2: { uint32_t t = newSlot(); S64(t, newArr()); S32(t + 12, K_ARRAY); for (int k = argc; k-- > 0;) rcopy(arrLval(t, k), arg(k)); rfree(res); memcpy(P(res), P(t), 16); gfree(t); return res; }
    case 3: { double v = rkind(arg(0)) == K_ARRAY; rfree(res); rraw(res, v); return res; }
    case 4: { rfree(res); S64(res, self); S32(res + 8, 0); S32(res + 12, K_OBJ); return res; }   // @@This@@
    case 5: if (rkind(arg(0)) == K_REAL) { double v = std::floor(LD(arg(0))); rfree(res); rraw(res, v); return res; } break;
    // Atajos de DRAINUS: la caja de dialogo y el marcador los llaman miles de veces por fotograma (en la Vita eran 10 us cada una)
    case 7: case 8: case 9: {   // variable_instance_get / set / exists con la variable ya conocida: sin pasar por Value, que copiaba los arrays enteros (la tabla de textos: 20 ms por llamada en la Vita)
        if (argc < (gLKind[id] == 8 ? 3 : 2) || rkind(arg(1)) != K_STRING) break;
        struct Rn { uint32_t t; int s; }; static Rn rn[256]; const char* tx = cstr(arg(1)); const uint32_t dt = (uint32_t)L64(arg(1)); Rn& R = rn[(dt >> 4) & 255];   // nombres ya vistos, comprobando el texto
        if (R.t != dt || strcmp(gVarName[R.s].c_str(), tx)) { static std::string nm; nm = tx; auto it = gSlotByName.find(nm); if (it == gSlotByName.end()) break; R = {dt, it->second}; }
        struct { int second; } const itv{R.s}, *it = &itv;
        uint32_t o = 0; const uint32_t q = arg(0);
        if (rkind(q) == K_OBJ && hostOf((uint32_t)L64(q))) o = (uint32_t)L64(q);
        else if (esNum(q)) { const int t = Value(rreal(q)).ival(); if (t == -5) break; gCtx.push_back({hostOf(self), hostOf(other)}); Instance* in = primero(t); gCtx.pop_back(); o = in ? guestOf(in) : 0; }
        if (!o) break;
        if (gLKind[id] == 7) { const uint32_t v = varRef(o, it->second); presta(v); rcopy(res, v); return res; }
        if (gLKind[id] == 8) { presta(arg(2)); rcopy(varRef(o, it->second), arg(2)); rnum(res, 0); return res; }
        const uint32_t v = slotPeek(hostOf(o), it->second); rnum(res, v && rkind(v) != K_UNDEF ? 1.0 : 0.0); return res; }
    case 10: if (rkind(arg(0)) == K_STRING) { rnum(res, largoDe((uint32_t)L64(arg(0)))); return res; } break;   // string_length
    case 17: if (argc > 1 && rkind(arg(0)) == K_STRING && rkind(arg(1)) == K_STRING && *cstr(arg(0))) { rnum(res, posDe(cstr(arg(0)), cstr(arg(1)))); return res; } break;   // string_pos
    case 23: if (argc == 1) { const uint32_t q = arg(0); uint32_t b = 0;   // string: un texto es el mismo; los enteros pequenos se guardan hechos
        if (rkind(q) == K_STRING) b = (uint32_t)L64(q);
        else if (rkind(q) == K_REAL) { const double d = LD(q); const int n = d >= 0 && d < 4096 ? (int)d : -1; if (n < 0 || (double)n != d) break;
            static std::vector<uint32_t> hechos(4096); uint32_t& h = hechos[n]; if (!h) { const std::string t = std::to_string(n); const uint32_t z = newSlot(); rrawStr(z, t.c_str(), t.size()); h = (uint32_t)L64(z); gfree(z); } b = h; }
        if (!b) break; S32(b + 8, L32(b + 8) + 1); rfree(res); S64(res, b); S32(res + 8, 0); S32(res + 12, K_STRING); return res; } break;
    case 21: if (argc > 1 && rkind(arg(0)) == K_STRING && rkind(arg(1)) == K_STRING && *cstr(arg(0)) && !strstr(cstr(arg(1)), cstr(arg(0)))) { rnum(res, 0); return res; } break;   // string_count sin ninguno
    case 22: if (argc > 2 && rkind(arg(0)) == K_STRING && rkind(arg(1)) == K_STRING && L64(arg(0)) && (!*cstr(arg(1)) || !strstr(cstr(arg(0)), cstr(arg(1))))) { const uint32_t b = (uint32_t)L64(arg(0)); S32(b + 8, L32(b + 8) + 1); rfree(res); S64(res, b); S32(res + 8, 0); S32(res + 12, K_STRING); return res; } break;   // string_replace_all sin nada que cambiar: el mismo texto
    case 11: if (argc > 1 && rkind(arg(0)) == K_STRING && esNum(arg(1))) {   // string_char_at
        letraDe(res, (uint32_t)L64(arg(0)), Value(rreal(arg(1))).ival()); return res; } break;
    case 12: if (esNum(arg(0))) { rnum(res, std::sin(rreal(arg(0)))); return res; } break;
    case 13: if (esNum(arg(0))) { rnum(res, std::cos(rreal(arg(0)))); return res; } break;
    case 14: if (esNum(arg(0))) { rnum(res, std::fabs(rreal(arg(0)))); return res; } break;
    case 15: if (argc > 1 && esNum(arg(0)) && esNum(arg(1))) { const double lo = rreal(arg(0)), hi = rreal(arg(1)); rnum(res, lo + G->random(hi - lo)); return res; } break;   // random_range
    case 16: if (argc > 11 && rkind(arg(1)) == K_REAL && LD(arg(1)) >= 0) {   // draw_sprite_part_ext
        double v[12]; bool ok = true; for (int k = 0; k < 12 && ok; k++) { ok = esNum(arg(k)); if (ok) v[k] = rreal(arg(k)); } if (!ok) break;
        const int spr = Value(v[0]).ival(); if (spr < 0 || spr >= (int)G->sprites.size() || G->sprites[spr].frames.empty()) return res;
        auto& f = G->sprites[spr].frames; const int nf = (int)f.size(), fi = (int)std::floor(v[1]) % nf;
        G->drawFramePart(f[fi], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], (uint32_t)(int64_t)v[10] & 0xFFFFFF, v[11]); return res; } break;
    case 20: if (argc <= 12) {   // integradas que solo miran numeros: sin listas intermedias
        Value v[12]; bool ok = true; for (int k = 0; k < argc && ok; k++) { const uint32_t q = arg(k); ok = esNum(q); if (ok) v[k] = Value(rreal(q)); } if (!ok) break;
        Instance *s = hostOf(self), *o = hostOf(other); Ctx cx{s, o ? o : s}; gLast = gLName[id].c_str(); const Value r = gLFn[id](*G, cx, v, argc);
        if (r.isReal()) rnum(res, r.r); else { rfree(res); fromValue(res, r); } return res; } break;
    default: break;
    }
    Instance *s = hostOf(self), *o = hostOf(other); auto& av = gPool[gNivel & 63]; av.clear();
    for (int k = 0; k < argc; k++) { uint32_t q = arg(k); Instance* h; if (rkind(q) == K_OBJ && (h = hostOf((uint32_t)L64(q)))) av.push_back(Value((double)h->id)); else av.push_back(toValue(q)); }
    Nivel nivel_; Value r;
    if (gLKind[id] >= 6 && gLKind[id] <= 9) { gCtx.push_back({s, o}); r = porNombre(gLName[id], av); gCtx.pop_back(); } else r = callB(gLName[id].c_str(), gLFn[id], s, o, av);
    rfree(res); fromValue(res, r); return res;
}
NAT(2242f30) { return legado(u32(rcx), u32(rdx), u32(r8), (int)r9, (int)L32(A5), u32(L64(A5 + 8)), rsp); }
NAT(2242d60) { return legado(u32(rcx), u32(rdx), u32(r8), (int)r9, (int)L32(A5), u32(L64(A5 + 8)), rsp); }
NAT(2243470) { return 0; }   // variables estaticas de los guiones: el juego no las usa
NAT(2243d30) { uint32_t o = u32(rcx), b = galloc(O_TAM); S64(b, gVtable); S32(b + O_CLASE, 3); S64(b + O_FLAG, rdx); S64(b + 0x98, r8); S64(o, b); S32(o + 8, 0); S32(o + 12, K_OBJ); return rcx; }   // metodo
static Value B(const char* n, std::initializer_list<Value> l, uint32_t self = 0, uint32_t other = 0) {   // n: siempre un texto fijo, vale su direccion como clave
    static std::unordered_map<const char*, BuiltinFn> visto; auto it = visto.find(n); if (it == visto.end()) it = visto.emplace(n, findBuiltin(n)).first;
    auto& a = gPool[gNivel & 63]; a.assign(l); Nivel nivel_; return callB(n, it->second, hostOf(self), hostOf(other), a);
}

// ---- juego
NAT(2282b40) {
    Sp sp_(rsp); if ((int)r8 <= 0) { B("instance_destroy", {}, u32(rcx), u32(rdx)); return 0; }
    B("instance_destroy", {toValue((uint32_t)L64(u32(r9)))}, u32(rcx), u32(rdx)); return 0;
}
static int cuenta(uint32_t self, uint32_t other, int t) { gCtx.push_back({hostOf(self), hostOf(other)}); std::vector<Instance*> v; targets(t, v); gCtx.pop_back(); return (int)v.size(); }
NAT(2282bc0) { int t = (int)r8; if (t >= 100000) return G->findInstance(t) != nullptr; if (t >= 0) return G->firstOf(t) != nullptr; return cuenta(u32(rcx), u32(rdx), t) > 0; }
NAT(2282c30) { return u32(cuenta(u32(rcx), u32(rdx), (int)r8)); }
NAT(2282c70) { B("room_goto_next", {}); return 0; }
NAT(22828f0) { logf("[yyc] el juego pide cerrarse en %s\n", cadena().c_str()); B("game_end", {}); return 0; }
NAT(229b180) { return B("keyboard_check", {(double)(int)rcx}).truthy(); }
NAT(226e4f0) { double a = X0.fd[0], b = X1.fd[0]; retD(a + G->random(b - a)); return 0; }
static inline bool esNum2(uint32_t p) { const uint32_t k = rkind(p); return k == K_REAL || k == K_BOOL; }
static uint64_t extremo(uint32_t out, int n, uint32_t args, bool mayor) {
    S64(out, 0); S32(out + 8, 0); S32(out + 12, K_REAL); if (n <= 0) return out;
    if (n == 2) { const uint32_t a = (uint32_t)L64(args), b = (uint32_t)L64(args + 8); if (esNum2(a) && esNum2(b)) { const double x = LD(a), y = LD(b); const uint32_t q = (mayor ? y > x : y < x) ? b : a; S64(out, L64(q)); S64(out + 8, L64(q + 8)); return out; } }
    uint32_t m = (uint32_t)L64(args); double v = rreal(m); for (int k = 1; k < n; k++) { uint32_t q = (uint32_t)L64(args + 8 * k); double w = rreal(q); if (mayor ? w > v : w < v) { v = w; m = q; } }
    rcopy(out, m, false); return out;
}
NAT(226e300) { return extremo(u32(rcx), (int)rdx, u32(r8), false); }
NAT(226e1c0) { return extremo(u32(rcx), (int)rdx, u32(r8), true); }
NAT(226e440) { float a = X0.f[0], b = X1.f[0], c = X2.f[0], d = X3.f[0]; retF((float)B("point_direction", {(double)a, (double)b, (double)c, (double)d}).num()); return 0; }
NAT(226e160) { retD(std::fabs(X0.fd[0])); return 0; }
NAT(226e170) { double c = std::cos(X0.fd[0]); retD(std::fabs(c) < LD(IMG + 0x303eb40u) ? 0.0 : c); return 0; }

// ---- dibujo
static int cuadro(uint32_t self, float sub) { Instance* i = hostOf(self); return sub < 0 ? (i ? (int)i->image_index : 0) : (int)sub; }
static uint32_t colorDe(uint32_t c) { return c & 0xffffff; }
NAT(227c150) { G->drawSpriteFrame((int)rdx, cuadro(u32(rcx), X2.f[0]), X3.f[0], LF(A5), LF(A5 + 8), LF(A5 + 16), LF(A5 + 24), colorDe(L32(A5 + 32)), LF(A5 + 40)); return 0; }
NAT(227c0d0) { G->drawSpriteFrame((int)rdx, cuadro(u32(rcx), X2.f[0]), X3.f[0], LF(A5), 1, 1, 0, 0xFFFFFF, G->drawAlpha); return 0; }
NAT(227bff0) { if (Instance* i = hostOf(u32(rcx))) G->drawInstanceDefault(i); return 0; }
NAT(227c240) { float l = X3.f[0]; B("draw_sprite_part", {(double)(int)rdx, (int)r8 < 0 ? (double)cuadro(u32(rcx), -1) : (double)(int)r8, (double)l, (double)LF(A5), (double)LF(A5 + 8), (double)LF(A5 + 16), (double)LF(A5 + 24), (double)LF(A5 + 32)}, u32(rcx)); return 0; }
NAT(227c320) { return u32(rcx) + ((u32(rdx) + (u32(r8) << 8)) << 8); }
NAT(227bfc0) { return (u32(rcx) >> 16) & 255; }
NAT(227bfd0) { return (u32(rcx) >> 8) & 255; }
NAT(227bfe0) { return u32(rcx) & 255; }
NAT(227c0b0) { B("draw_set_font", {(double)(int)rcx}); return 0; }
NAT(227c0c0) { G->drawHalign = (int)rcx; return 0; }
NAT(2299190) { G->drawColour = colorDe(u32(rcx)); return 0; }
NAT(2299140) { G->drawAlpha = X0.f[0]; return 0; }
NAT(2299110) { float a = X0.f[0], b = X1.f[0], c = X2.f[0], d = X3.f[0]; 
    if (!L8(A5)) { const uint32_t cc = G->drawColour; float xy[8] = {a, b, c + 1, b, c + 1, d + 1, a, d + 1}, uv[8] = {0}; uint32_t c4[4] = {cc, cc, cc, cc}; gfx::quad(-1, xy, uv, c4, (float)G->drawAlpha); return 0; }   // como draw_rectangle
    B("draw_rectangle", {(double)a, (double)b, (double)c, (double)d, (double)(L8(A5) != 0)}); return 0; }
NAT(2295b50) { B("shader_set", {(double)(int)rcx}); return 0; }
NAT(2295b00) { B("shader_reset", {}); return 0; }
NAT(2295be0) { static const BuiltinFn f = findBuiltin("shader_set_uniform_f"); auto& a = gPool[gNivel & 63]; a.clear(); for (int k = 0; k < (int)rcx; k++) a.push_back(toValue((uint32_t)L64(u32(rdx) + 8 * k))); Nivel nivel_; callB("shader_set_uniform_f", f, nullptr, nullptr, a); return 0; }
NAT(227c330) { B("surface_set_target", {(double)(int)rcx}); return 1; }
NAT(2296cb0) { B("surface_reset_target", {}); return 1; }
NAT(2296ba0) { float l = X1.f[0], t = X2.f[0], w = X3.f[0]; B("draw_surface_part_ext", {(double)(int)rcx, (double)l, (double)t, (double)w, (double)LF(A5), (double)LF(A5 + 8), (double)LF(A5 + 16), (double)LF(A5 + 24), (double)LF(A5 + 32), (double)colorDe(L32(A5 + 40)), (double)LF(A5 + 48)}); return 1; }
NAT(2287ca0) { if (!rcx) { warn1("ini_open sin nombre en " + cadena()); } B("ini_open", {Value::str(gstr(u32(rcx)))}); return 0; }
// Los avisos del juego llevan los botones del mando de PS4 (gris apagado, L1/R1, START sin texto): se cambian por los de la Vita, dibujados aqui (tools/botones.py)
bool iconosVita(Game& g, const std::string& png) {
    int w = 0, h = 0; const int tex = gfx::loadDynamic(png, w, h); if (tex == -1 || w < 26 * 16 || h < 18) return false;
    for (auto& s : g.sprites) if (s.name == "pad_button_ps4" && s.w == 26 && s.h == 18) {
        for (size_t k = 0; k < s.frames.size() && k < 16; k++) { SFrame f; f.tex = tex; f.texW = w; f.texH = h; f.sx = (int)k * 26; f.sy = 0; f.sw = 26; f.sh = 18; f.tx = 0; f.ty = 0; f.bw = 26; f.bh = 18; s.frames[k] = f; }
        return true;
    }
    return false;
}
static const int BOT_VITA[9] = {32771, 32769, 32772, 32771, 32778, 32769, 32770, 32773, 32774};   // disparo, absorber, superbomba, misil, pausa, aceptar, cancelar, velocidad, lento
static uint32_t instSlot(Instance* i, const std::string& n);
static double mandoVita(const std::string& sec, const std::string& k, double d) {   // reparto de serie: cuadrado disparo y misil, cruz absorber, triangulo bomba, L velocidad, R giro
    if (sec != "keyconfig" || k.size() != 3 || k[0] != 'b') return d;
    const int q = atoi(k.c_str() + 1); return q >= 0 && q < 9 ? BOT_VITA[q] : d;
}
NAT(2287de0) { double d = X2.fd[0]; d = mandoVita(gstr(u32(rcx)), gstr(u32(rdx)), d); retD(B("ini_read_real", {Value::str(gstr(u32(rcx))), Value::str(gstr(u32(rdx))), d}).num()); return 0; }
NAT(2287e40) { double d = X2.fd[0]; B("ini_write_real", {Value::str(gstr(u32(rcx))), Value::str(gstr(u32(rdx))), d}); return 0; }

static uint32_t globalSlot(const std::string& n); bool yycInstSetN(Instance* i, const std::string& n, double v); bool yycInstGetN(Instance* i, const std::string& n, double& v);
// Pantalla inicial: la del juego (sala on) ofrece resolucion, vsync y teclas F1/F2, que en la Vita no existen. Aqui solo volumen e
// idioma: arriba/abajo elige la fila, izquierda/derecha la cambia y cualquier boton empieza. La logica sigue siendo la del juego: solo se
// le esconde la cruceta cuando no le toca. VS_INICIAL=0 o save/sininicial: la original.
static int gIniFila = 0;
static double iniVar(Instance* i, const char* n) { double v = 0; yycInstGetN(i, n, v); return v; }
static Instance* iniMando() { static int o = -1; if (o < 0) for (size_t k = 0; k < G->d.objects.size(); k++) if (G->d.objects[k].name == "input_task") o = (int)k; for (auto& p : G->insts) if (p->alive && p->obj == o) return p.get(); return nullptr; }
static std::vector<std::string> iniIdiomas() {
    std::vector<std::string> r; uint32_t s = globalSlot("lang"); if (!s || rkind(s) != K_ARRAY) return r;
    const uint32_t a = (uint32_t)L64(s); const int n = a ? (int)L32(a + A_LEN) : 0; for (int k = 0; k < n && k < 32; k++) { uint32_t q = arrGet(s, k); r.push_back(rkind(q) == K_STRING ? toValue(q).toString() : "?"); } return r;
}
static void iniPaso(int fn, Instance* s) {
    static int izq = 0, der = 0; static const char* n[4] = {"button_up_count", "button_down_count", "button_left", "button_right"}; double v[4] = {0, 0, 0, 0};
    Instance* m = iniMando(); const bool quieto = iniVar(s, "goto") != 0; double idioma = 0; const int ni = (int)iniIdiomas().size();
    if (m) {
        for (int k = 0; k < 4; k++) v[k] = iniVar(m, n[k]);
        if (!quieto && (v[0] == 1 || v[1] == 1)) gIniFila ^= 1;
        izq = v[2] ? izq + 1 : 0; der = v[3] ? der + 1 : 0;
        if (!quieto && gIniFila == 1 && ni && yycGlobalGetN("language", idioma)) {
            auto toca = [](int c) { return c == 1 || (c >= 30 && c % 12 == 0); };
            const int d = (toca(der) ? 1 : 0) - (toca(izq) ? 1 : 0); if (d) yycGlobalSetN("language", ((int)idioma + d + ni) % ni);
        }
        for (int k = 0; k < (gIniFila == 1 ? 4 : 2); k++) yycInstSetN(m, n[k], 0);
    }
    const uint32_t g = guestOf(s); gCtx.push_back({s, s}); llama(gFn[fn].fn, g, g, 0, 0, nullptr, 0); gCtx.pop_back();
    if (m && m->alive) for (int k = 0; k < (gIniFila == 1 ? 4 : 2); k++) yycInstSetN(m, n[k], v[k]);
}
static bool iniDibuja(Instance* s) {
    Game& g = *G; double fuente = 0, vol = 0, idi = 0; const auto L = iniIdiomas();
    if (L.empty() || !yycGlobalGetN("font7", fuente) || fuente < 1000 || !yycGlobalGetN("sound", vol) || !yycGlobalGetN("language", idi)) return false;
    const uint32_t N = 0, B = 0xFFFFFF; const int f0 = g.fontCur, h0 = g.drawHalign; g.fontCur = (int)fuente - 1000;
    auto caja = [](float x1, float y1, float x2, float y2, uint32_t c) { float xy[8] = {x1, y1, x2, y1, x2, y2, x1, y2}, uv[8] = {0}; uint32_t c4[4] = {c, c, c, c}; gfx::quad(-1, xy, uv, c4, 1); };
    auto pon = [&](double x, double y, const std::string& t, int al, uint32_t c) { g.drawHalign = al; g.drawText(x, y, t, 1, 1, 0, c, c, c, c, 1, -1, -1); };
    g.drawSpriteFrame(430, 0, 0, 0, 1, 1, 0, B, 1);
    const int v = (int)std::max(0.0, std::min(100.0, vol)), ni = (int)L.size(); const char* nom[2] = {"SOUND VOLUME", "LANGUAGE"};
    const std::string val[2] = {"[ " + std::to_string(v) + " ]", "[ " + L[((int)idi % ni + ni) % ni] + " ]"}; const float y[2] = {120, 172};
    for (int k = 0; k < 2; k++) {
        const bool sel = gIniFila == k; if (sel) caja(180, y[k] - 3, 460, y[k] + 11, N);
        pon(186, y[k], nom[k], 0, sel ? B : N); pon(400, y[k], val[k], 1, sel ? B : N);
    }
    caja(180, 137, 460, 147, N); caja(182, 139, 458, 145, B); caja(182, 139, 182 + 276 * v / 100.f, 145, N);
    pon(320, 206, "[UP][DOWN] SELECT   [LEFT][RIGHT] CHANGE", 1, N);
    if (!gSteamVer.empty()) pon(40, 296, "STEAM VER " + gSteamVer.substr(0, gSteamVer.find(' ')), 0, N);
    const bool luz = iniVar(s, "anim_count") >= 20; caja(440, 291, 601, 305, N); if (!luz) caja(441, 292, 600, 304, B);
    pon(520, 295, "PRESS ANY BUTTON", 1, luz ? B : N);
    g.fontCur = f0; g.drawHalign = h0; return true;
}
static void iniCorre(int fn, Instance* s) { const uint32_t g = guestOf(s); gCtx.push_back({s, s}); llama(gFn[fn].fn, g, g, 0, 0, nullptr, 0); gCtx.pop_back(); }
static void cajaDe(const float* q, float& x0, float& y0, float& x1, float& y1) { x0 = std::min(std::min(q[0], q[2]), std::min(q[4], q[6])); x1 = std::max(std::max(q[0], q[2]), std::max(q[4], q[6])); y0 = std::min(std::min(q[1], q[3]), std::min(q[5], q[7])); y1 = std::max(std::max(q[1], q[3]), std::max(q[5], q[7])); }
// Ajustes (game_setting_system), como en Wonder Labyrinth: fuera las filas 2 a 4 (vibracion, resolucion y V-Sync); las de debajo suben.
static bool gAjusteAbajo = false; static float gAjX = 0, gAjY = 0;   // la fila elegida es de las que suben; esquina del marco (lo primero que dibuja Draw_0)
static const float AJ2 = 137, AJ5 = 203, AJF = 269;   // filas de 22 puntos: donde empiezan la 2 y la 5, y donde acaba la 7
static bool ajFiltro(int tex, float* q, const float* uv, const uint32_t* c, float alfa) {
    float x0, y0, x1, y1; cajaDe(q, x0, y0, x1, y1); if (tex >= 0 && x1 - x0 > 620 && y1 - y0 > 330) { gAjX = x0; gAjY = y0; } x0 -= gAjX; x1 -= gAjX; y0 -= gAjY; y1 -= gAjY; const float m = (y0 + y1) / 2;
    if (y1 - y0 > 40) {   // el marco de todas las filas es un solo dibujo de 640x360: se parte y se quita el trozo de en medio
        if (tex < 0 || y0 > 1 || y1 < 330) return true;
        auto trozo = [&](float a, float b, float da, float db) { float z[8], u[8]; const float h = y1 - y0;
            for (int k = 0; k < 4; k++) { const float t = ((k < 2 ? a : b) - y0) / h; z[2 * k] = q[2 * k]; z[2 * k + 1] = (k < 2 ? da : db) + gAjY; u[2 * k] = uv[2 * k]; u[2 * k + 1] = uv[1] + (uv[5] - uv[1]) * t; }
            gfx::gFiltroQuad = nullptr; gfx::quad(tex, z, u, c, alfa); gfx::gFiltroQuad = ajFiltro; };
        const float d = AJ5 - AJ2; trozo(y0, AJ2, y0, AJ2); trozo(AJ5, AJF + 6, AJ2, AJF + 6 - d); trozo(AJF + 6, AJF + 40, AJF + 6 - d, AJF + 40); trozo(AJF + 40, y1, AJF + 40, y1); return false;
    }
    if (m < 88 || m > AJF + 2) return true;
    const bool flecha = x1 - x0 < 14 && x0 >= 38 && x1 <= 54;   // las del cursor caen en la fila vecina
    if (flecha ? gAjusteAbajo : m >= AJ5) { for (int k = 1; k < 8; k += 2) q[k] -= AJ5 - AJ2; return true; }
    return flecha || m < AJ2;
}
static void ajustes(int fn, Instance* s, bool dibuja) {
    const double antes = iniVar(s, "config_V");
    if (dibuja) { gAjusteAbajo = antes >= 5 && antes <= 7; gAjX = gAjY = 0; gfx::gFiltroQuad = ajFiltro; iniCorre(fn, s); gfx::gFiltroQuad = nullptr; return; }
    iniCorre(fn, s); if (!s->alive) return;
    const double v = iniVar(s, "config_V"); if (v >= 2 && v <= 4) yycInstSetN(s, "config_V", antes <= 1 ? 5 : 1);
}
// Menu de botones (config_c; los textos los pone input_task): sin la columna del teclado. L + R restablece (en PC era F2).
static Instance* objVivo(const char* n, int& o) { if (o == -1) { o = -2; for (size_t k = 0; k < G->d.objects.size(); k++) if (G->d.objects[k].name == n) o = (int)k; } if (o < 0) return nullptr; for (auto& p : G->insts) if (p->alive && p->obj == o) return p.get(); return nullptr; }
static float gBtX = 0, gBtY = 0;
static bool btFiltro(int tex, float* q, const float*, const uint32_t*, float) {
    float x0, y0, x1, y1; cajaDe(q, x0, y0, x1, y1); x0 -= gBtX; x1 -= gBtX; y0 -= gBtY; y1 -= gBtY;
    return tex < 0 || !(x0 >= 313 && x1 <= 442 && y0 >= 20 && y1 <= 325);
}
static void botones(int fn, Instance* s, Instance* m) {   // paso de input_task con el menu abierto
    static bool antes = false; const bool lr = G->in.gpBtn[4] && G->in.gpBtn[5], pulsa = lr && !antes && iniVar(m, "changebutton") == 0; antes = lr;
    const bool f2 = G->in.pressed[113]; if (pulsa) G->in.pressed[113] = true;
    iniCorre(fn, s); G->in.pressed[113] = f2;
    if (pulsa && s->alive) { const uint32_t a = instSlot(s, "temp_button"); if (a && rkind(a) == K_ARRAY) for (int k = 0; k < 9; k++) { const uint32_t e = arrLval(a, k); rfree(e); rraw(e, BOT_VITA[k]); } }
}
// Menu del titulo: "QUIT GAME" (en la Vita se sale con el boton PS) pasa a ser "ACHIEVEMENTS" y abre los logros (logros.cpp).
// Mientras estan abiertos el titulo no avanza ni recibe el mando.
std::string yycIdioma() { double i = 0; const auto L = iniIdiomas(); return !L.empty() && yycGlobalGetN("language", i) ? L[((int)i % (int)L.size() + L.size()) % L.size()] : ""; }
static void titulo(int fn, Instance* s) {
    const uint32_t a = instSlot(s, "select_list");
    if (a && rkind(a) == K_ARRAY) { uint32_t q = arrGet(a, 3); if (rkind(q) == K_STRING && toValue(q).toString() == "QUIT GAME") { uint32_t e = arrLval(a, 3); rfree(e); rrawStr(e, "ACHIEVEMENTS"); } }
    static bool antes[16] = {}; bool toca[16];
    const float ex = G->in.gpAxis[0], ey = G->in.gpAxis[1];
    for (int k = 0; k < 16; k++) {
        bool b = G->in.gpBtn[k]; b = b || (k == 12 && ey < -0.5f) || (k == 13 && ey > 0.5f) || (k == 14 && ex < -0.5f) || (k == 15 && ex > 0.5f);
        toca[k] = b && !antes[k]; antes[k] = b;
    }
    const bool acepta = toca[0] || G->in.pressed[90], vuelve = toca[1] || G->in.pressed[88];
    if (logrosTituloAbierto()) { logrosTituloPaso(toca[15] - toca[14], toca[13] - toca[12], vuelve); return; }
    if (acepta && iniVar(s, "varcount") == 3 && iniVar(s, "done") == 0 && iniVar(s, "wakeup") == 0) { logrosTituloAbrir(); return; }
    iniCorre(fn, s);
}
static bool inicial(int fn, Instance* s) {
    enum { P0, D0, AP, AD74, AD0, AD73, BP, BD74, CD0, CD73, TP, NF }; static int f[NF] = {-2}, oc = -1;
    if (f[0] == -2) { if (const char* e = getenv("VS_INICIAL")) gInicial = atoi(e) != 0;
        static const char* n[NF] = {"on_game_Step_0", "on_game_Draw_0", "game_setting_system_Step_0", "game_setting_system_Draw_74", "game_setting_system_Draw_0", "game_setting_system_Draw_73", "input_task_Step_0", "input_task_Draw_74", "config_c_Draw_0", "config_c_Draw_73", "title_c_Step_0"};
        for (int k = 0; k < NF; k++) { auto i = gFnByName.find(std::string("gml_Object_") + n[k]); f[k] = i == gFnByName.end() ? -1 : i->second; } }
    if (!gInicial || !s) return false;
    int k = 0; while (k < NF && f[k] != fn) k++; if (k == NF) return false;
    if (k == P0) { iniPaso(fn, s); return true; }
    if (k == D0) return iniDibuja(s);
    if (k == TP) { titulo(fn, s); return true; }
    if (k <= AD73) { ajustes(fn, s, k != AP); return true; }
    Instance* m = objVivo("config_c", oc); if (!m) return false;
    if (k == BP) { botones(fn, s, m); return true; }
    if (k == BD74) gBtX = gBtY = 0; else { double vx = G->views[0].xview, vy = G->views[0].yview; gBtX = (float)vx; gBtY = (float)vy; }
    if (k == BD74) { const float x = 312, y = 21, xy[8] = {x, y, x + 60, y, x + 60, y + 10, x, y + 10}, uv[8] = {0}; const uint32_t c4[4] = {0x101010, 0x101010, 0x101010, 0x101010}; gfx::quad(-1, xy, uv, c4, 1); }   // rotulo KEYBOARD (va en la imagen de fondo)
    gfx::gFiltroQuad = btFiltro; iniCorre(fn, s); gfx::gFiltroQuad = nullptr;
    return true;
}

// Las grabaciones de las demos (recording_stage04_1 y stage01_1) son 8 listas de unos 5000 valores escritas como 3 MB de codigo: no
// se traducen, se leen del .exe. Cada valor es  lea rdx,[constante] ... call copiar(1b70);  el nombre de la lista,  mov edx,[variable].
static uint64_t grabacion(uint32_t self, uint32_t res, uint32_t rva, uint32_t tam) {
    std::vector<uint8_t> b(tam); size_t n = leeExe(rva - 0x1000 + 0x400, b.data(), tam);
    uint32_t dx = 0, var = 0; std::vector<uint32_t> v; int listas = 0; if (res) { rfree(res); S64(res, 0); S32(res + 8, 0); S32(res + 12, K_UNDEF); }
    for (size_t p = 0; p + 7 <= n; p++) {
        int32_t r; 
        if (b[p] == 0x48 && b[p + 1] == 0x8d && b[p + 2] == 0x15) { memcpy(&r, &b[p + 3], 4); dx = rva + (uint32_t)p + 7 + r; p += 6; }
        else if (b[p] == 0x8b && b[p + 1] == 0x15) { memcpy(&r, &b[p + 2], 4); uint32_t t = rva + (uint32_t)p + 6 + r; if (t > VARTAB && t < VARTAB + 16 * NVARTAB && (t - VARTAB) % 16 == 8) var = t; }
        else if (b[p] == 0xe8) {
            memcpy(&r, &b[p + 1], 4); const uint32_t t = rva + (uint32_t)p + 5 + r;
            if (t == 0x1b70) { v.push_back(dx); p += 4; }
            else if (t == 0x2242f30) {
                uint32_t q = newSlot(); S64(q, newArr()); S32(q + 12, K_ARRAY); for (size_t k = v.size(); k-- > 0;) rcopy(arrLval(q, (int)k), IMG + v[k]);
                if (var) setVar(hostOf(self), self, (int)L32(IMG + var), SIN_IDX, q);
                rfree(q); gfree(q); logf("[yyc] grabacion %x lista %d: %d valores en %s\n", rva, ++listas, (int)v.size(), var ? nombreVar((int)L32(IMG + var)).c_str() : "?"); v.clear(); p += 4;
            }
        }
    }
    return res;
}
NAT(aa30) { return grabacion(u32(rcx), u32(r8), 0xaa30, 1569700); }
NAT(1fb810) { return grabacion(u32(rcx), u32(r8), 0x1fb810, 1404220); }

std::string yycCadena() { return cadena(); }
// ---- arranque
Value yycCall(Game&, int fn, Ctx& x, Value* args, int argc) {
    if (fn < 0 || fn >= (int)gFn.size() || !gFn[fn].fn) return Value();
    GmlFn& gf = gFn[fn];
    if (!gf.clase) { gf.clase = gf.nombre.compare(0, 11, "gml_Script_") == 0 ? 1 : 2; if (gf.clase == 2) for (const uint32_t* q = g_solodib; *q; q++) if (*q == gf.rva) { gf.clase = 3; break; } }
    if (gf.clase == 3 && x.self) { G->drawInstanceDefault(x.self); return Value(); }
    if (!gDepth && inicial(fn, x.self)) return Value();
    // DRAINUS: eventos Draw que solo dibujan: en los fotogramas que no se pintan no se ejecutan. La lista se comprobo con las huellas
    // de las 7 fases (work/salta_todo.sh). No anadir sin repetirlo: gauge, player_vision y senkan_front_ob SI cambian la partida.
    if (!gDepth && gfx::discarding()) {
        static const char* const solo[] = {"stage03_senkan_back_ob_Draw_0", "NSenemy_0_079_Draw_0", "stage03_frex_background_Draw_72", "NSenemy_0_012_Draw_0",
                                           "stage05_drive_ob_Draw_0", "NSenemy_0_107_Draw_0", "NSenemy_0_073_Draw_0", "stage05_frex_background_Draw_72"};
        static std::vector<signed char> es; if (es.size() < gFn.size()) es.resize(gFn.size(), -1);
        if (es[fn] < 0) { es[fn] = 0; if (!gf.nombre.compare(0, 11, "gml_Object_")) for (const char* n : solo) if (!gf.nombre.compare(11, std::string::npos, n)) es[fn] = 1; }
        if (es[fn]) return Value();
    }
    const bool med = gYycPerf && !gDepth; const double t0 = med ? momoNowUs() : 0;
    gCtx.push_back({x.self, x.other}); Value r; const uint32_t gs = x.self ? guestOf(x.self) : gGlobalBlk, go = x.other ? guestOf(x.other) : gs;
    if (gf.clase == 1) {
        uint32_t res = newSlot(), arr = galloc(8 * (argc + 1)); for (int k = 0; k < argc; k++) { uint32_t q = galloc(16); fromValue(q, args[k]); S64(arr + 8 * k, q); }
        uint64_t p[1] = {arr}; llama(gFn[fn].fn, gs, go, res, (uint64_t)argc, p, 1); r = toValue(res);
        for (int k = 0; k < argc; k++) { uint32_t q = (uint32_t)L64(arr + 8 * k); rfree(q); gfree(q); }
        gfree(arr); rfree(res); gfree(res);
    } else llama(gFn[fn].fn, gs, go, 0, 0, nullptr, 0);
    gCtx.pop_back();
    if (med) { double dt = momoNowUs() - t0; auto& q = gPerfFn[fn]; q.first += dt; q.second++; if (dt > gPeorUs) { gPeorUs = dt; gPeorFn = fn; } }
    return r;
}
#ifdef __vita__
}
static const uint32_t IMG_TAM = 0x3332000u - IMG_BASE;   // .rdata y .data del .exe (14 MB)
extern "C" { alignas(4096) uint8_t g_image[IMG_TAM]; }
namespace vs {
#endif
static bool loadImage(std::string& err) {
    std::vector<uint8_t> h(4096); size_t n = leeExe(0, h.data(), h.size()); if (!n) { err = "no se puede abrir " + gYycExe; return false; }
    auto h32 = [&](uint32_t o) { uint32_t v = 0; if (o + 4 <= n) memcpy(&v, &h[o], 4); return v; }; uint32_t pe = h32(60);
    if (h32(pe) != 0x4550 || (h32(pe + 4) & 0xffff) != 0x8664 || h32(pe + 48) != 0x40000000u || h32(pe + 52) != 1) { err = "no es el ejecutable de Windows esperado"; return false; }
    const uint32_t tam = h32(pe + 24 + 56);
#ifdef __vita__
    (void)tam; static uint8_t* monton = (uint8_t*)memalign(64, ARENA_SIZE + PILA_SIZE); if (!monton) { err = "sin memoria para la logica"; return false; }
    memset(g_image, 0, IMG_TAM); ARENA = (uint32_t)(uintptr_t)monton;
#else
    if (!VirtualAlloc((void*)(uintptr_t)IMG, tam, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) { err = "memoria baja ocupada"; return false; }
    ARENA = 0x40000000u; while (!VirtualAlloc((void*)(uintptr_t)ARENA, ARENA_SIZE + PILA_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) if ((ARENA += 0x1000000u) > 0x60000000u) { err = "memoria baja ocupada"; return false; }
#endif
    gHeapTop = ARENA; gPilaTope = ARENA + ARENA_SIZE + PILA_SIZE - 0x100;
    uint32_t ns = h32(pe + 4) >> 16, so = pe + 24 + (h32(pe + 20) & 0xffff), rl = 0, rn = h32(pe + 24 + 112 + 44);
    for (uint32_t k = 0; k < ns; k++) {
        uint32_t vs = h32(so + 40 * k + 8), va = h32(so + 40 * k + 12), rs = h32(so + 40 * k + 16), ro = h32(so + 40 * k + 20), m = std::min(vs, rs);
        if (va == h32(pe + 24 + 112 + 40)) rl = ro;
        if (va < 0x2563000u || va >= 0x3332000u) continue;   // solo los datos: el codigo ya va traducido
        if (leeExe(ro, P(IMG + va), m) != m) { err = "lectura incompleta"; return false; }
    }
    std::vector<uint8_t> r(rn); if (!rl || leeExe(rl, r.data(), rn) != rn) { err = "sin tabla de reubicacion"; return false; }
    for (uint32_t p = 0; p + 8 <= rn;) {
        uint32_t page, bs; memcpy(&page, &r[p], 4); memcpy(&bs, &r[p + 4], 4); if (bs < 8) break;
        if (page >= 0x2563000u && page < 0x3332000u) for (uint32_t k = 8; k + 2 <= bs; k += 2) { uint16_t e; memcpy(&e, &r[p + k], 2); if ((e >> 12) == 10) { uint32_t a = IMG + page + (e & 4095); S64(a, L64(a) - 0x140000000ull + IMG); } }
        p += bs;
    }
    return true;
}
// textos fijos: cada constructor estatico del juego es una lista de  lea rcx,[destino]; lea rdx,[letras]; call crear; lea rcx,[..]; call atexit
// Avisos del menu de botones escritos dentro del programa: sin teclado ni nombres de PC. En ellos el (1) es el icono del mando y el (2) el de la tecla.
static uint32_t textoVita(uint32_t p) {
    static const char* t[][2] = {{"-\u2460or\u2461  ", "-\u2460  "}, {"-\u2461  ", "-\u2460  "}, {"-F2KEY", "-L+R"}, {"gp_face1", "CROSS"}, {"gp_face2", "CIRCLE"}, {"gp_face3", "SQUARE"}, {"gp_face4", "TRIANGLE"},
        {"gp_shoulderl", "L"}, {"gp_shoulderr", "R"}, {"gp_select", "SELECT"}, {"gp_start", "START"}};
    const char* q = (const char*)P(p); if (*q != '-' && *q != 'g') return p;
    for (auto& k : t) if (!strcmp(q, k[0])) { const size_t n = strlen(k[1]) + 1; const uint32_t r = galloc((uint32_t)n); memcpy(P(r), k[1], n); return r; }
    return p;
}
static bool textosFijos(std::string& err) {
    if (const char* e = getenv("VS_INICIAL")) gInicial = atoi(e) != 0;
    int nt = 0; std::vector<uint8_t> v(1u << 20); uint32_t v0 = 0; size_t vn = 0;   // ventana de 1 MB: leer 64 KB por constructor tardaba 18 s en la Vita
    for (int k = 0; k < NINI; k++) {
        uint32_t rva = (uint32_t)L64(IMG + INITAB + 8 * k) - IMG; if (!L64(IMG + INITAB + 8 * k) || rva >= FIN_JUEGO) continue;
        if (!vn || rva < v0 || rva + 65536 > v0 + vn) { v0 = rva & ~0xfffu; vn = leeExe(v0 - 0x1000 + 0x400, v.data(), v.size()); }
        if (rva >= v0 + vn) { err = "lectura incompleta"; return false; }
        const uint8_t* b = &v[rva - v0]; const size_t n = std::min<size_t>(65536, v0 + vn - rva); uint32_t c = 0, d = 0;
        for (size_t p = 0; p + 7 < n;) {
            auto rel = [&](int o) { int32_t v; memcpy(&v, &b[p + o], 4); return v; };
            if (b[p] == 0x48 && b[p + 1] == 0x8d && b[p + 2] == 0x0d) { c = rva + (uint32_t)p + 7 + rel(3); p += 7; }
            else if (b[p] == 0x48 && b[p + 1] == 0x8d && b[p + 2] == 0x15) { d = rva + (uint32_t)p + 7 + rel(3); p += 7; }
            else if (b[p] == 0xe8 || b[p] == 0xe9) {
                uint32_t t = rva + (uint32_t)p + 5 + rel(1); const bool fin = b[p] == 0xe9; p += 5;
                if (t == 0x2242a50u) { const uint32_t tx = gInicial ? textoVita(IMG + d) : IMG + d; uint32_t s = galloc(16); S64(s, tx); S32(s + 8, 0x40000000u); S32(s + 12, 0x80000000u | (uint32_t)strlen((const char*)P(tx))); S64(IMG + c, s); S32(IMG + c + 8, 0); S32(IMG + c + 12, K_STRING); nt++; }
                else if (t != 0x251ad14u) { err = "constructor desconocido"; return false; }
                if (fin) break;
            }
            else if (b[p] == 0x48 && b[p + 1] == 0x83 && (b[p + 2] == 0xec || b[p + 2] == 0xc4)) p += 4;
            else if (b[p] == 0xc3) break;
            else if (b[p] == 0x90) p++;
            else { char m[80]; std::snprintf(m, sizeof m, "constructor %x: byte %02x en %x", rva, b[p], (unsigned)p); err = m; return false; }
        }
    }
    logf("[yyc] textos fijos: %d\n", nt); return true;
}
bool yycOn() { return gOn; }
extern bool gMomoDraw;
bool yycInit(Game& g, std::string& err) {
    G = &g; if (!loadImage(err)) return false;
    if (gstr((uint32_t)L64(IMG + GMLTAB)).compare(0, 4, "gml_") || gstr((uint32_t)L64(IMG + FUNTAB)) != "instance_create_depth") { err = "version del juego distinta de la esperada"; return false; }
    if (const char* e = getenv("YYC_PERF")) { gYycPerf = true; gYycLentoUs = atof(e); }
    gVtable = galloc(64); for (int k = 0; k < 8; k++) S64(gVtable + 8 * k, MAGIC_REF);
    gGlobalBlk = galloc(O_TAM); S64(gGlobalBlk, gVtable); S64(PGLOBAL, gGlobalBlk); gZero = galloc(16); t_cpu.mxcsr = 0x1f80;
    gTeb = galloc(0x100); { uint32_t t = galloc(8 * 64), q = galloc(256); S64(gTeb + 0x58, t); for (int k = 0; k < 64; k++) S64(t + 8 * k, q); for (int k = 0; k < 64; k++) S32(q + 4 * k, 0x80000000u); }
    if (!textosFijos(err)) return false;
    for (int k = 0; k < NGML; k++) {
        uint32_t e = IMG + GMLTAB + 24 * k; std::string n = gstr((uint32_t)L64(e)); uint32_t rva = (uint32_t)L64(e + 8) - IMG; fn_t f = buscaFn(rva);
        if (!f) logf("[yyc] sin traducir: %s %x\n", n.c_str(), rva);
        S32((uint32_t)L64(e + 16) + 8, 100000u + k); gFnByName[n] = k; gFn.push_back({n, f, rva});
    }
    std::string integ, falta;
    for (int k = 0; k < NVARTAB; k++) {
        uint32_t e = IMG + VARTAB + 16 * k; std::string n = gstr((uint32_t)L64(e));
        static const char* extra[] = {"view_camera", "view_surface_id", "os_type", "display_aa", "sprite_xoffset", "sprite_yoffset", "os_device", "debug_mode", "room_last"};
        static const bool viejo = getenv("VS_BGA") != nullptr; int bv = n == "background_alpha" && !viejo ? 0 : builtinVarByName(n); bool x = bv != 0; for (auto q : extra) x = x || n == q;   // background_alpha: en este juego es una variable suya
        if (x) { S32(e + 8, (uint32_t)gBName.size()); gBName.push_back(n); gBv.push_back(bv); integ += n + " "; }
        else { auto it = gSlotByName.find(n); if (it == gSlotByName.end()) { it = gSlotByName.emplace(n, (int)gVarName.size()).first; gVarName.push_back(n); } S32(e + 8, 100000u + it->second); }
    }
    logf("[yyc] integradas: %s\n", integ.c_str()); int ok = 0;
    for (int k = 0; k < NFUNTAB; k++) {
        uint32_t e = IMG + FUNTAB + 16 * k; std::string n = gstr((uint32_t)L64(e)); S32(e + 8, (uint32_t)k); gLName.push_back(n); gLFn.push_back(findBuiltin(n));
        int kd = n == "array_length" || n == "array_length_1d" || n == "array_height_2d" ? 1 : n == "@@NewGMLArray@@" ? 2 : n == "is_array" ? 3 : n == "@@This@@" ? 4 : n == "floor" ? 5 : n == "variable_instance_get" ? 7 : n == "variable_instance_set" ? 8 : n == "variable_instance_exists" ? 9 : n.rfind("variable_instance_", 0) == 0 ? 6 : n == "string_pos" ? 17 : n == "string_count" ? 21 : n == "string" ? 23 : n == "string_replace_all" ? 22 : n == "tilemap_get_at_pixel" || n == "collision_circle" || n == "collision_point" || n == "camera_get_view_x" || n == "camera_get_view_y" || n == "point_distance" || n == "point_direction" || n == "round" || n == "audio_is_playing" || n == "gpu_set_blendmode" || n == "gpu_set_fog" || n == "shader_set" || n == "shader_reset" || n == "shader_set_uniform_f" || n == "draw_sprite_pos" || n == "draw_surface_part_ext" ? 20 : n == "string_length" ? 10 : n == "string_char_at" ? 11 : n == "sin" ? 12 : n == "cos" ? 13 : n == "abs" ? 14 : n == "random_range" ? 15 : n == "draw_sprite_part_ext" ? 16 : 0; gLKind.push_back(kd);
        if (kd || gLFn.back()) ok++; else falta += n + " ";
    }
    if (!falta.empty()) logf("[yyc] faltan funciones integradas: %s\n", falta.c_str());
    gOn = true; gMomoDraw = true;
    static const char* kEv[] = {"Create", "Destroy", "Alarm", "Step", "Collision", "Keyboard", "Mouse", "Other", "Draw", "KeyPress", "KeyRelease", "Trigger", "CleanUp", "Gesture", "PreCreate"};
    int ne = 0, nm = 0, nr = 0, nx = 0; uint32_t mx = 100000;
    for (auto& o : g.d.objects) for (auto& e : o.events) {
        const std::string b = "gml_Object_" + o.name + "_" + (e.type >= 0 && e.type < 15 ? kEv[e.type] : "?") + "_"; auto it = gFnByName.find(b + std::to_string(e.sub));
        if (it == gFnByName.end() && e.type == 4 && e.sub < g.d.objects.size()) it = gFnByName.find(b + g.d.objects[e.sub].name);
        if (it != gFnByName.end()) { e.code = YYC_CODE_BASE + it->second; ne++; } else { e.code = -1; if (nm++ < 10) logf("[yyc] evento sin funcion: %s%d\n", b.c_str(), (int)e.sub); }
    }
    for (auto& s : g.d.scripts) { auto it = gFnByName.find(s.name.rfind("gml_Script_", 0) == 0 ? s.name : "gml_Script_" + s.name); if (it != gFnByName.end()) s.code = YYC_CODE_BASE + it->second; }
    for (auto& r : g.d.rooms) {
        r.code = -1; int c0 = 1 << 30; for (auto& i : r.insts) if (i.code >= 0) c0 = std::min(c0, i.code);
        for (auto& i : r.insts) {
            mx = std::max(mx, (uint32_t)i.id); if (i.code < 0) continue;
            auto it = gFnByName.find("gml_RoomCC_" + r.name + "_" + std::to_string(i.code - c0) + "_Create");
            if (it != gFnByName.end()) { i.code = YYC_CODE_BASE + it->second; nr++; } else { if (nx++ < 5) logf("[yyc] instancia con codigo sin funcion: %s %d (%d)\n", r.name.c_str(), i.code, c0); i.code = -1; }
        }
    }
    if ((int)mx >= g.nextId) g.nextId = (int)mx + 1;
    int ng = 0; for (auto& q : gFn) if (q.nombre.compare(0, 17, "gml_GlobalScript_") == 0 && q.fn) { uint32_t res = newSlot(); uint64_t p[1] = {0}; llama(q.fn, gGlobalBlk, gGlobalBlk, res, 0, p, 1); rfree(res); gfree(res); ng++; }
    logf("[yyc] funciones %d; variables %d + %d integradas; integradas %d/%d; eventos %d (sin funcion %d); instancias con codigo %d (sin funcion %d); guiones globales %d\n", (int)gFn.size(), (int)gVarName.size(), (int)gBName.size(), ok, NFUNTAB, ne, nm, nr, nx, ng);
    return true;
}

// ---- pruebas e informes
void yycGlobalList(const char* q) { for (size_t s = 0; s < gGlobalSlots.size(); s++) if (gGlobalSlots[s] && rkind(gGlobalSlots[s]) != K_UNDEF && gVarName[s].find(q) != std::string::npos) logf("[global] %s = %s\n", gVarName[s].c_str(), rstr(gGlobalSlots[s]).c_str()); }
void yycDumpState(int frame) {   // VS_DUMPYY=cuadro [VS_DUMPOBJ=objeto: con sus variables] [VS_GLOBALES=texto]
    if (const char* q = getenv("VS_GLOBALES")) yycGlobalList(q);
    const char* q = getenv("VS_DUMPOBJ");
    for (auto& p : G->insts) {
        Instance* i = p.get(); if (!i->alive || (q && G->d.objects[i->obj].name != q)) continue;
        logf("[estado] %d %s x %.3f y %.3f spr %d img %.2f vis %d prof %.0f\n", frame, G->d.objects[i->obj].name.c_str(), (double)i->x, (double)i->y, i->sprite, (double)i->image_index, (int)i->visible, (double)i->depth);
        if (q) for (uint32_t s = 0; s < gVarName.size(); s++) if (uint32_t a = slotPeek(i, s)) logf("   %s = %s\n", gVarName[s].c_str(), rstr(a).c_str());
    }
}
void yycHangReport(char* out, size_t cap) { std::string s = gDepth ? cadena() : "(fuera de la logica)"; std::snprintf(out, cap, "%s | ultima integrada %s | profundidad %d", s.c_str(), gLast, gDepth); }
void yycReport() { logf("[yyc] avisos distintos: %d; monton %u KiB\n", (int)gWarned.size(), (gHeapTop - ARENA) / 1024); }
static uint64_t hval(uint64_t h, uint32_t a, int prof) {
    uint32_t k = rkind(a); h = h * 1099511628211ull ^ k; if (k == K_STRING) { for (const char* s = cstr(a); *s; s++) h = h * 1099511628211ull ^ (uint8_t)*s; return h; }
    if (k == K_ARRAY) { uint32_t b = (uint32_t)L64(a), n = b ? L32(b + A_LEN) : 0; if (prof < 6) for (uint32_t i = 0; i < n; i++) h = hval(h, (uint32_t)L64(b + A_DAT) + 16 * i, prof + 1); return h; }
    return k == K_REAL || k == K_INT64 || k == K_BOOL ? h * 1099511628211ull ^ L64(a) : h;
}
uint64_t yycHashSlots(uint64_t h, const Instance* i) { for (uint32_t s = 0; s < gVarName.size(); s++) if (uint32_t a = slotPeek(i, s)) if (rkind(a) != K_UNDEF) h = hval(h ^ s * 31, a, 0); return h; }
uint64_t yycHashGlobales(uint64_t h) { for (uint32_t s = 0; s < gGlobalSlots.size(); s++) if (gGlobalSlots[s] && rkind(gGlobalSlots[s]) != K_UNDEF) h = hval(h * 31 + s, gGlobalSlots[s], 0); return h; }
std::string yycPeorEvento(bool limpia) { if (gPeorFn < 0) return ""; char b[160]; std::snprintf(b, sizeof b, " | peor evento %s %.1f ms", gFn[gPeorFn].nombre.c_str() + 4, gPeorUs / 1000); if (limpia) { gPeorUs = 0; gPeorFn = -1; } return b; }
void yycPerfFrame(int frame) {
    static int n = 0; if (!gYycPerf || (++n < 300 && frame >= 0) || n < 30) return;
    std::vector<std::pair<double, int>> v; double tot = 0; for (auto& q : gPerfFn) { v.push_back({q.second.first, q.first}); tot += q.second.first; } std::sort(v.rbegin(), v.rend());
    std::string s; char b[200]; for (size_t k = 0; k < v.size() && k < 14; k++) { std::snprintf(b, sizeof b, " | %s %.2f ms (%d)", gFn[v[k].second].nombre.c_str() + 4, v[k].first / 1000 / n, gPerfFn[v[k].second].second / n); s += b; }
    logf("[yycperf] f%d %s total %.2f ms/fotograma%s\n", frame, G->d.rooms[G->room].name.c_str(), tot / 1000 / n, s.c_str());
    if (!gBPerf.empty()) { std::vector<std::pair<double, std::string>> w; for (auto& q : gBPerf) w.push_back({q.second.first, q.first}); std::sort(w.rbegin(), w.rend()); s.clear(); for (size_t k = 0; k < w.size() && k < 12; k++) { std::snprintf(b, sizeof b, " | %s %.2f ms (%d)", w[k].second.c_str(), w[k].first / 1000 / n, gBPerf[w[k].second].second / n); s += b; } logf("[yycperf]   integradas%s\n", s.c_str()); gBPerf.clear(); }
    { extern double gFasePunto[24]; double lo = 0, di = 0; s.clear(); for (int k = 0; k < 24; k++) { const double q = gFasePunto[k] / 1000 / n; (k < 12 ? lo : di) += q; if (q >= 0.05) { std::snprintf(b, sizeof b, " | %s%d %.2f", k < 12 ? "L" : "D", k < 12 ? k : k - 12, q); s += b; } gFasePunto[k] = 0; } logf("[yycperf]   fases: logica %.2f dibujo %.2f%s\n", lo, di, s.c_str()); }
    if (!gNPerf.empty()) { std::vector<std::pair<double, uint32_t>> w; for (auto& q : gNPerf) w.push_back({q.second.us, q.first}); std::sort(w.rbegin(), w.rend()); s.clear(); for (size_t k = 0; k < w.size() && k < 16; k++) { std::snprintf(b, sizeof b, " | %x %.2f ms (%d)", (unsigned)w[k].second, w[k].first / 1000 / n, gNPerf[w[k].second].n / n); s += b; } logf("[yycperf]   nativas%s\n", s.c_str()); gNPerf.clear(); }
#ifdef __vita__
    if (gYycLentoUs == 4) {   // en que lineas del juego se va el tiempo (muestreo desde otro nucleo)
        static bool puesto = false; if (!puesto) { puesto = true; SceUID h = sceKernelCreateThread("vs_lineas", hiloLineas, 0x10000100, 0x2000, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr); if (h >= 0) sceKernelStartThread(h, 0, nullptr); }
        std::vector<std::pair<uint32_t, int>> w; uint32_t tt = gMuesTot; for (int k = 0; k < 2048; k++) if (gMues[k].n) { w.push_back({gMues[k].n, k}); }
        std::sort(w.rbegin(), w.rend()); std::string t; for (size_t k = 0; k < w.size() && k < 40; k++) { char b[120]; std::snprintf(b, sizeof b, " | %s:%u %.1f%%", gstr(gMues[w[k].second].nom).c_str(), (unsigned)gMues[w[k].second].lin, 100.0 * w[k].first / (tt ? tt : 1)); t += b; }
        if (tt) logf("[lineas] %u muestras%s\n", (unsigned)tt, t.c_str()); for (auto& q : gMues) q = Mues{}; gMuesTot = 0;
    }
#endif
    gMideNat = gYycLentoUs == 3; gPerfFn.clear(); n = 0;
}
bool yycGlobalGet(int, double&) { return false; }
bool yycGlobalSet(int, double) { return false; }
static bool numero(uint32_t a) { return a && rkind(a) != K_UNDEF && rkind(a) != K_STRING && rkind(a) != K_ARRAY; }
static uint32_t globalSlot(const std::string& n) { auto it = gSlotByName.find(n); return it == gSlotByName.end() || (size_t)it->second >= gGlobalSlots.size() ? 0 : gGlobalSlots[it->second]; }
bool yycGlobalGetN(const std::string& n, double& v) { uint32_t s = globalSlot(n); if (!numero(s)) return false; v = rreal(s); return true; }
bool yycGlobalSetN(const std::string& n, double v) { uint32_t s = globalSlot(n); if (!numero(s)) return false; rraw(s, v); return true; }
static uint32_t instSlot(Instance* i, const std::string& n) { auto it = gSlotByName.find(n); return it == gSlotByName.end() ? 0 : slotPeek(i, (uint32_t)it->second); }
bool yycInstGetN(Instance* i, const std::string& n, double& v) { uint32_t a = instSlot(i, n); if (!numero(a)) return false; v = rreal(a); return true; }
bool yycInstSetN(Instance* i, const std::string& n, double v) { uint32_t a = instSlot(i, n); if (!numero(a)) return false; rraw(a, v); return true; }
void yycPruebaFija(const std::string& n, double v) {   // solo pruebas: "variable" (global) u "Objeto:variable"
    const size_t c = n.find(':'); if (c == std::string::npos) { yycGlobalSetN(n, v); return; }
    for (auto& p : G->insts) if (p->alive && G->d.objects[p->obj].name.compare(0, std::string::npos, n, 0, c) == 0) yycInstSetN(p.get(), n.substr(c + 1), v);
}
void yycInstCambios(Instance*, const char*, int) {}
void yycGlobCambios(int) {}
// ---- atajos de la logica traducida (x64rapido.h): numeros directos; lo demas, a la version traducida G_*
extern "C" {
#define G5(n) uint64_t G_##n(uint32_t rsp, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9);
#define G4(n) uint64_t G_##n(uint32_t rsp, uint64_t rcx, uint64_t rdx, uint64_t r9);
G5(1ac0) G5(1910) G4(9310) G4(4700) G5(36b0) G5(9010) G5(9210) G5(35f0) G5(37d0) G5(194860) G5(6600) G5(1bee50) G5(1bbacd0) G5(1cd240) G5(1c9e00) G5(1ca2e0)
uint64_t G_1a40(uint32_t rsp, uint32_t rcx_, uint64_t rdx, uint64_t r8, uint64_t r9);
#define SUELTA(k) ((0x46u >> ((k) & 31)) & 1)   // tipos con duennos: texto, array y objeto
#define EPS LD(IMG + 0x303eb40u)
uint32_t r_1a40(uint32_t sp, uint32_t p) {
    const uint32_t k = rkind(p);
    if (k == K_STRING) { if (uint32_t b = (uint32_t)L64(p)) strSuelta(b); S64(p, 0); return 0; }
    if (k == K_ARRAY || k == K_PTR) return (uint32_t)G_1a40(sp, p, 0, 0, 0);
    return 0;
}
uint32_t r_1ac0(uint32_t sp, uint32_t d, uint32_t s) {
    if (d == s) return d;
    const uint32_t kd = L32(d + 12), ks = L32(s + 12);
    if (!SUELTA(ks) && (ks & 0xffffffu) != K_ARRAY) { const uint64_t a = L64(s), b = L64(s + 8); if (SUELTA(kd)) r_1a40(sp, d); S64(d, a); S64(d + 8, b); return d; }
    if ((ks & 0xffffffu) == K_STRING) { const uint32_t b = (uint32_t)L64(s); const uint64_t t = L64(s + 8); if (b) S32(b + 8, L32(b + 8) + 1); if (SUELTA(kd)) r_1a40(sp, d); S64(d, b); S64(d + 8, t); return d; }
    return (uint32_t)G_1ac0(sp, d, s, 0, 0);
}
static inline bool nr(uint32_t p) { const uint32_t k = rkind(p); return k == K_REAL || k == K_BOOL; }   // el "si/no" guarda un numero normal y las cuentas lo tratan igual
#define DOSNUM(a, b) (nr(a) && nr(b))
static inline void SD(uint32_t a, double v) { memcpy(P(a), &v, 8); }
uint32_t r_1910(uint32_t sp, uint32_t a, uint32_t b) { if (DOSNUM(a, b)) { SD(a, LD(a) - LD(b)); return a; } return (uint32_t)G_1910(sp, a, b, 0, 0); }
uint32_t r_9310(uint32_t sp, uint32_t a, uint32_t b) { if (DOSNUM(a, b)) { SD(a, LD(b) + LD(a)); return a; } return (uint32_t)G_9310(sp, a, b, 0); }
uint32_t r_4700(uint32_t sp, uint32_t a, uint32_t b) { if (DOSNUM(a, b)) { SD(a, LD(b) * LD(a)); return a; } return (uint32_t)G_4700(sp, a, b, 0); }
uint32_t r_36b0(uint32_t sp, uint32_t a, uint32_t b) { if (nr(a)) { SD(a, (double)(int32_t)b + LD(a)); return a; } return (uint32_t)G_36b0(sp, a, b, 0, 0); }
uint32_t r_1bee50(uint32_t sp, uint32_t a) { if (nr(a)) { SD(a, X1.fd[0] + LD(a)); return a; } return (uint32_t)G_1bee50(sp, a, 0, 0, 0); }
uint32_t r_mulk(uint32_t sp, uint32_t d, uint32_t s, int32_t k) { if (nr(s)) { const double v = LD(s); const uint64_t t = L64(s + 8); S64(d + 8, t); SD(d, (double)k * v); return d; } return (uint32_t)G_9010(sp, d, s, (uint32_t)k, 0); }
uint32_t r_resk(uint32_t sp, uint32_t d, uint32_t s, int32_t k) { if (nr(s)) { const double v = LD(s); const uint64_t t = L64(s + 8); S64(d + 8, t); SD(d, v - (double)k); return d; } return (uint32_t)G_9210(sp, d, s, (uint32_t)k, 0); }
uint32_t r_6600(uint32_t sp, uint32_t d, uint32_t s) { if (nr(s)) { const double v = LD(s); const uint64_t t = L64(s + 8); S64(d + 8, t); SD(d, X2.fd[0] * v); return d; } return (uint32_t)G_6600(sp, d, s, 0, 0); }
uint32_t r_1cd240(uint32_t sp, uint32_t d, uint32_t s) { if (nr(s)) { const double v = LD(s); const uint64_t t = L64(s + 8); S64(d + 8, t); SD(d, v - X2.fd[0]); return d; } return (uint32_t)G_1cd240(sp, d, s, 0, 0); }
static double senoDe(double ang, int cosn) {
    struct C { uint64_t k; double v; bool hay; }; static C m[2][1024];
    const double x = LD(IMG + 0x2565b28u) * ang; uint64_t k; memcpy(&k, &x, 8); C& c = m[cosn][((uint32_t)(k >> 32) * 2654435761u ^ (uint32_t)k * 0x9E3779B1u) >> 22];
    if (!c.hay || c.k != k) { c.k = k; c.v = cosn ? std::cos(x) : std::sin(x); if (cosn && std::fabs(c.v) < EPS) c.v = 0; c.hay = true; }
    return c.v;
}
uint32_t r_seno(uint32_t sp, uint32_t self, uint32_t other, uint32_t res, int32_t argc, int cosn) {   // sin360 y cos360: guiones del juego de una linea; se recuerdan los ultimos angulos
    if (argc > 0) { const uint32_t a = (uint32_t)L64((uint32_t)L64(sp + 0x28)); if (nr(a)) { const double v = senoDe(LD(a), cosn); S64(DUENNO, self); rraw(res, v); return res; } }
    return (uint32_t)(cosn ? G_1ca2e0(sp, self, other, res, (uint32_t)argc) : G_1c9e00(sp, self, other, res, (uint32_t)argc));
}
uint32_t r_35f0(uint32_t sp, uint32_t a, uint32_t b) { if (nr(a)) { const double d = LD(a) - (double)(int32_t)b; return std::fabs(d) <= EPS ? 0 : d < 0; } return (uint32_t)G_35f0(sp, a, b, 0, 0); }
uint32_t r_37d0(uint32_t sp, uint32_t a, uint32_t b) { if (nr(a)) { const double d = LD(a) - (double)(int32_t)b; return std::fabs(d) <= EPS || d < 0; } return (uint32_t)G_37d0(sp, a, b, 0, 0); }
uint32_t r_194860(uint32_t sp, uint32_t v, uint32_t i) {
    if (rkind(v) == K_ARRAY) if (uint32_t a = (uint32_t)L64(v)) if (i < L32(a + A_LEN)) { if (!L64(a + A_DUE)) S64(a + A_DUE, L64(DUENNO)); return (uint32_t)L64(a + A_DAT) + 16 * i; }
    return (uint32_t)G_194860(sp, v, i, 0, 0);
}
uint32_t r_1bbacd0(uint32_t sp, uint32_t d, uint32_t s) {   // solo el contenido: el tipo ya lo puso quien llama
    const uint32_t k = rkind(s); if (k == K_ARRAY) { const uint32_t a = (uint32_t)L64(s); S64(d, a); if (a) { S32(a + A_REF, L32(a + A_REF) + 1); if (!L64(a + A_DUE)) S64(a + A_DUE, L64(DUENNO)); } return 0; }
    if (k != K_STRING) return (uint32_t)G_1bbacd0(sp, d, s, 0, 0);
    const uint32_t b = (uint32_t)L64(s); if (b) S32(b + 8, L32(b + 8) + 1); S64(d, b); return b;
}
uint32_t r_var(uint32_t o, uint32_t id) { return varRapida(o, id - 100000u); }
uint32_t r_2228a30(uint32_t a) { X0.fd[0] = nr(a) ? LD(a) : rreal(a); X0.q[1] = 0; return 0; }
uint32_t r_2228340(uint32_t a) { const uint32_t k = rkind(a); return k == K_REAL || k == K_BOOL ? CVTT32(LD(a)) : k == K_INT32 || k == K_INT64 ? L32(a) : CVTT32(rreal(a)); }
uint32_t r_2226fa0(uint32_t a) { if (nr(a)) return LD(a) > 0.5; return (uint32_t)N_2226fa0(a, 0, 0, 0, 0); }
uint32_t r_224d760(uint32_t a, uint32_t b) {
    if (rkind(a) == K_STRING && rkind(b) == K_STRING) { if (L64(a) == L64(b)) return 0; const int q = strcmp(cstr(a), cstr(b)); return q < 0 ? 0xffffffffu : q > 0; }
    if (DOSNUM(a, b)) { const double d = LD(a) - LD(b); return std::fabs(d) <= X2.fd[0] ? 0 : d < 0 ? 0xffffffffu : 1; } return (uint32_t)N_224d760(a, b, 0, 0, 0); }
uint32_t r_legado(uint32_t self, uint32_t other, uint32_t res, int32_t argc, uint32_t sp) {   // las tres mas pedidas, sin preparar la llamada
    const uint32_t A = sp + 0x28, id = L32(A), args = (uint32_t)L64(A + 8);
    if (id < gLKind.size()) {
        const int k = gLKind[id];
        if (k == 11 && argc > 1) { const uint32_t a = (uint32_t)L64(args), b = (uint32_t)L64(args + 8); if (rkind(a) == K_STRING && nr(b)) { letraDe(res, (uint32_t)L64(a), Value(LD(b)).ival()); return res; } }
        else if (k == 10) { const uint32_t a = (uint32_t)L64(args); if (rkind(a) == K_STRING) { rnum(res, largoDe((uint32_t)L64(a))); return res; } }
        else if (k == 5) { const uint32_t a = (uint32_t)L64(args); if (nr(a)) { rnum(res, std::floor(LD(a))); return res; } }
    }
    return (uint32_t)legado(self, other, res, argc, (int)id, args, sp);
}
// Cartel de WARNING en reposo: sus dos filas de franjas quedan 11 puntos por encima y 12 por debajo de la pantalla.
// Se gastan los mismos 360 numeros al azar y se deja el pincel como lo dejaba el bucle.
uint32_t r_avisoFuera(uint32_t self, uint32_t bajo) {
    static const bool no = getenv("VS_AVISO") != nullptr; if (no || bajo) return 0;
    static int kPos = -1, kY = -1; if (kPos < 0) { kPos = gSlotByName.at("waning_pos_y"); kY = gSlotByName.at("yy"); }
    Instance* i = hostOf(self); if (!i) return 0;
    const uint32_t a = slotPeek(i, kPos), b = slotPeek(i, kY); if (!a || !b || !nr(a) || !nr(b) || std::fabs(LD(a)) > 1e-6) return 0;   // tras el primer cartel no vuelve a 0 justo: -9,7e-17
    if (std::fabs(LD(b) - G->views[0].yview) > 6 || G->views[0].hview > 360.5) return 0;
    for (int k = 0; k < 360; k++) G->random(1.0);
    G->drawAlpha = 1; G->drawColour = 0xffffff; return 1;
}
// Dialogos (textbox Draw_74, linea 231): cada letra se busca en la lista de simbolos redondos, letra a letra, en cada fotograma. Si no es uno de
// ellos, se deja el contador al final, como quedaria tras recorrerla entera.
uint32_t r_sinSimbolo(uint32_t self, uint32_t rbp) {
    const uint32_t J = rbp + 616; if (rkind(J) != K_REAL || LD(J) != 0 || rkind(rbp) != K_STRING || !L64(rbp) || !esNum(rbp + 496)) return 0;
    static int kV = -1; if (kV < 0) kV = gSlotByName.at("test_text");
    Instance* i = hostOf(self); const uint32_t v = i ? slotPeek(i, kV) : 0; if (!v || rkind(v) != K_ARRAY || !L64(v)) return 0;
    const int k = Value(rreal(rbp + 496)).ival(); if (k < 0 || k >= (int)L32((uint32_t)L64(v) + A_LEN)) return 0;
    const uint32_t e = arrLval(v, k); if (rkind(e) != K_STRING || !*cstr(e) || strstr(cstr(rbp), cstr(e))) return 0;
    rraw(J, (double)largoDe((uint32_t)L64(rbp))); return 1;
}
// Guiones del juego que se llaman cientos de veces por fotograma, hechos directamente. Si algo no es lo corriente devuelven 0 (sin haber tocado
// nada) y sigue la version traducida.
static inline uint32_t varDe(const Instance* i, int& k, const char* n) { if (k < 0) k = gSlotByName.at(n); return slotPeek(i, k); }
static inline int cmpD(double a, double b) { const double d = a - b; return std::fabs(d) <= EPS ? 0 : d < 0 ? -1 : 1; }
static bool sinPausa() {   // pauseon != 1, pause falso, resume != 1
    static int a = -1, b = -1, c = -1; const Instance* p = primero(253); if (!p) return false;
    const uint32_t A = varDe(p, a, "pauseon"), B = varDe(p, b, "pause"), C = varDe(p, c, "resume");
    return A && B && C && nr(A) && nr(B) && nr(C) && cmpD(LD(A), 1) && !(LD(B) > 0.5) && cmpD(LD(C), 1);
}
uint32_t r_pausa(uint32_t self, uint32_t res) { if (!sinPausa()) return 0; S64(DUENNO, self); S32(res + 12, K_UNDEF); S64(res, 0); return 1; }
uint32_t r_fuera(uint32_t self, uint32_t res, int32_t argc, uint32_t args) {   // fuera de la pantalla mas un margen
    if (argc < 2) return 0; const Instance* i = hostOf(self); const uint32_t mx = (uint32_t)L64(args), my = (uint32_t)L64(args + 8); if (!i || !nr(mx) || !nr(my)) return 0;
    const double vx = (double)G->views[0].xview, vy = (double)G->views[0].yview; double l, t, r, b; G->bbox(i, l, t, r, b);
    const bool f = cmpD(t - LD(my), vy + 360) > 0 || cmpD(b + LD(my), vy) < 0 || cmpD(l - LD(mx), vx + 640) > 0 || cmpD(r + LD(mx), vx) < 0;
    S64(DUENNO, self); S32(res + 12, K_BOOL); SD(res, f ? 1.0 : 0.0); return 1;
}
uint32_t r_corre(uint32_t res, int32_t argc, uint32_t args) {   // array_shift(lista, desde, hasta): corre los elementos un puesto
    if (argc < 3) return 0; const uint32_t v = (uint32_t)L64(args), d = (uint32_t)L64(args + 8), h = (uint32_t)L64(args + 16); if (rkind(v) != K_ARRAY || !nr(d) || !nr(h)) return 0;
    const uint32_t a = (uint32_t)L64(v); if (!a) return 0; const int n = (int)L32(a + A_LEN), ini = (int)LD(d), fin = (int)LD(h); if (n <= 0 || ini < 0 || fin < 0 || ini != LD(d) || fin != LD(h)) return 0;
    const int k = n > fin ? fin : n; if (k <= ini) return 0;
    S32(res + 12, K_UNDEF); S64(res, 0); rcopy(res, v, false); S64(DUENNO, 0x1e8746ull);
    arrLval(res, k); const uint32_t e = (uint32_t)L64((uint32_t)L64(res) + A_DAT);
    rfree(e + 16 * k); memmove(P(e + 16 * (ini + 1)), P(e + 16 * ini), 16 * (size_t)(k - ini)); rretain(e + 16 * (ini + 1)); return 1;
}
// TestCollision (cada bala, cada fotograma): si el punto no toca a ninguno de los objetos de la lista, el contador se deja al final
uint32_t r_sinPunto(uint32_t self, uint32_t rbp) {
    const uint32_t v = rbp + 0x1c0, X = rbp + 0x30, Y = rbp + 0x40, V = IMG + 0x2fff030u; const Instance* i = hostOf(self);
    if (!i || rkind(v) != K_ARRAY || !L64(v) || !nr(X) || !nr(Y) || !nr(V)) return 0;
    const uint32_t a = (uint32_t)L64(v), n = L32(a + A_LEN), d = (uint32_t)L64(a + A_DAT); const bool si = LD(V) > 0.5; const double x = LD(X), y = LD(Y);
    for (uint32_t k = 0; k < n; k++) { const uint32_t e = d + 16 * k; if (!nr(e)) return 0; const double o = LD(e); if (o < 0 || o >= (double)G->d.objects.size() || o != (int)o || puntoEnObjeto(*G, i, (int)o, x, y, si, si) >= 0) return 0; }
    S32(rbp + 436, K_REAL); SD(rbp + 424, (double)n); return 1;
}
int r_casilla(uint32_t rbp) {   // casilla vacia: 1; ninguna de las 31 formas: 2
    const uint32_t c = rbp + 0x200; if (!nr(c)) return 0; const double d = LD(c); return std::fabs(d) <= EPS ? 1 : d < -0.5 || d > 30.5 ? 2 : 0;
}
uint32_t r_humo(uint32_t self) {   // estela de los misiles de la fase 4 (150 a la vez)
    Instance* i = hostOf(self); if (!i || !sinPausa()) return 0;
    static int a = -1, b = -1, c = -1, d = -1, e = -1, f = -1, g = -1;
    const uint32_t vida = varDe(i, a, "life"), al = varDe(i, b, "alpha"), dir = varDe(i, c, "set_dir"), vel = varDe(i, d, "set_speed"), vX = varDe(i, e, "velocity_X"), vM = varDe(i, f, "velocity_max"), vS = varDe(i, g, "velocity_speed");
    for (uint32_t q : { vida, al, dir, vel, vX, vM, vS }) if (!q || rkind(q) != K_REAL) return 0;
    if (cmpD(LD(vida), 0) > 0) SD(vida, LD(vida) + -1.0); else if (cmpD(LD(al), 0) > 0) SD(al, LD(al) - 0.02); else return 0;
    G->setBuiltin(BV_X, i, -1, Value(i->x + senoDe(LD(dir), 0) * LD(vel))); G->setBuiltin(BV_Y, i, -1, Value(i->y + senoDe(LD(dir), 1) * LD(vel)));
    G->setBuiltin(BV_X, i, -1, Value(i->x - LD(vX))); if (cmpD(LD(vX), LD(vM)) < 0) SD(vX, LD(vX) + LD(vS));
    setVar(i, self, (int)L32(IMG + 0x3021268u), SIN_IDX, al); S64(DUENNO, self); return 1;
}
}
static int humoDirecto(Instance* i);
int (*gPasoLote(int o))(Instance*) {   // Step directo de objetos con cientos de instancias
    static int humo = -2; if (humo == -2) { humo = -1; if (yycOn() && !getenv("VS_SINLOTE")) for (size_t k = 0; k < G->d.objects.size(); k++) if (G->d.objects[k].name == "stage04_missile_smoke") humo = (int)k; }
    return o == humo ? humoDirecto : nullptr;
}
static int humoDirecto(Instance* i) { const uint64_t d = L64(DUENNO); const int r = (int)r_humo(guestOf(i)); S64(DUENNO, d); return r; }
extern "C" {
uint32_t r_getO(uint32_t o, int32_t id, int32_t idx, uint32_t v) { return (uint32_t)getO(o, id, idx, v); }
uint32_t r_setO(uint32_t o, int32_t id, int32_t idx, uint32_t v) { return (uint32_t)setO(o, id, idx, v); }
uint32_t r_getR(uint32_t o, int32_t id, int32_t idx, uint32_t v) { return (uint32_t)getR(o, id, idx, v); }
uint32_t r_setR(uint32_t o, int32_t id, int32_t idx, uint32_t v) { return (uint32_t)setR(o, id, idx, v); }
}
} // namespace vs
