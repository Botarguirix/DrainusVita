/* Atajos de las operaciones con valores que mas repite la logica traducida (sumar, copiar, comparar, leer variables).
 * Las funciones r_* estan en motor/src/yyc.cpp: resuelven el caso corriente (numeros) y dejan el resto a la version traducida.
 * rapido.sh cambia en el C generado "=G_1910(" por "=R_1910(", etc. No contiene nada del juego. */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#define R3(n) uint32_t r_##n(uint32_t sp, uint32_t a, uint32_t b);
R3(1ac0) R3(1910) R3(9310) R3(4700) R3(36b0) R3(35f0) R3(37d0) R3(194860)
#undef R3
uint32_t r_1a40(uint32_t sp, uint32_t a);
uint32_t r_mulk(uint32_t sp, uint32_t a, uint32_t b, int32_t k);
uint32_t r_resk(uint32_t sp, uint32_t a, uint32_t b, int32_t k);
uint32_t r_6600(uint32_t sp, uint32_t a, uint32_t b);
uint32_t r_1cd240(uint32_t sp, uint32_t a, uint32_t b);
uint32_t r_seno(uint32_t sp, uint32_t self, uint32_t other, uint32_t res, int32_t argc, int cosn);
uint32_t r_1bee50(uint32_t sp, uint32_t a);
uint32_t r_1bbacd0(uint32_t sp, uint32_t a, uint32_t b);
uint32_t r_var(uint32_t o, uint32_t id);
uint32_t r_2228a30(uint32_t a);
uint32_t r_2228340(uint32_t a);
uint32_t r_2226fa0(uint32_t a);
uint32_t r_224d760(uint32_t a, uint32_t b);
uint32_t r_legado(uint32_t self, uint32_t other, uint32_t res, int32_t argc, uint32_t sp);
uint32_t r_avisoFuera(uint32_t self, uint32_t i);
uint32_t r_sinSimbolo(uint32_t self, uint32_t rbp);
uint32_t r_getO(uint32_t o, int32_t id, int32_t idx, uint32_t v);
uint32_t r_setO(uint32_t o, int32_t id, int32_t idx, uint32_t v);
uint32_t r_getR(uint32_t o, int32_t id, int32_t idx, uint32_t v);
uint32_t r_setR(uint32_t o, int32_t id, int32_t idx, uint32_t v);
#ifdef __cplusplus
}
#endif
#define U3(x) ((uint32_t)(x))
#define R_1ac0(sp, a, b, ...) r_1ac0(sp, U3(a), U3(b))
#define R_1b70(sp, a, b, ...) r_1ac0(sp, U3(a), U3(b))
#define R_1910(sp, a, b, ...) r_1910(sp, U3(a), U3(b))
#define R_9310(sp, a, b, ...) r_9310(sp, U3(a), U3(b))
#define R_4700(sp, a, b, ...) r_4700(sp, U3(a), U3(b))
#define R_36b0(sp, a, b, ...) r_36b0(sp, U3(a), U3(b))
#define R_35f0(sp, a, b, ...) r_35f0(sp, U3(a), U3(b))
#define R_37d0(sp, a, b, ...) r_37d0(sp, U3(a), U3(b))
#define R_194860(sp, a, b, ...) r_194860(sp, U3(a), U3(b))
#define R_1a40(sp, a, ...) r_1a40(sp, U3(a))
#define R_9010(sp, a, b, k, ...) r_mulk(sp, U3(a), U3(b), (int32_t)(k))
#define R_9210(sp, a, b, k, ...) r_resk(sp, U3(a), U3(b), (int32_t)(k))
#define R_6600(sp, a, b, ...) r_6600(sp, U3(a), U3(b))
#define R_1bee50(sp, a, ...) r_1bee50(sp, U3(a))
#define R_1bbacd0(sp, a, b, ...) r_1bbacd0(sp, U3(a), U3(b))
#define RVAR(t, o, id, ...) r_var(U3(o), U3(id))
#define RN_2228a30(a, ...) r_2228a30(U3(a))
#define RN_2228340(a, ...) r_2228340(U3(a))
#define RN_2226fa0(a, ...) r_2226fa0(U3(a))
#define RN_224d760(a, b, ...) r_224d760(U3(a), U3(b))
#define RN_224e880(o, id, i, v, ...) r_getO(U3(o), (int32_t)(id), (int32_t)(i), U3(v))
#define RN_224f920(o, id, i, v, ...) r_setO(U3(o), (int32_t)(id), (int32_t)(i), U3(v))
#define RN_224fe00(o, id, i, v, ...) r_getR(U3(o), (int32_t)(id), (int32_t)(i), U3(v))
#define RN_224fb30(o, id, i, v, ...) r_getR(U3(o), (int32_t)(id), (int32_t)(i), U3(v))
#define RN_224f5a0(o, id, i, v, ...) r_setR(U3(o), (int32_t)(id), (int32_t)(i), U3(v))
#define RN_2250710(o, id, i, v, ...) r_setR(U3(o), (int32_t)(id), (int32_t)(i), U3(v))
#define RN_2242f30(a, b, c, d, sp) r_legado(U3(a), U3(b), U3(c), (int32_t)(d), (sp))
#define R_1cd240(sp, a, b, ...) r_1cd240(sp, U3(a), U3(b))
#define R_1c9e00(sp, a, b, c, d) r_seno(sp, U3(a), U3(b), U3(c), (int32_t)(d), 0)
#define R_1ca2e0(sp, a, b, c, d) r_seno(sp, U3(a), U3(b), U3(c), (int32_t)(d), 1)
