// Funciones integradas de GameMaker que usa DRAINUS y no tenia el motor.
#include "runtime.h"
#include "gfx.h"
#include <algorithm>
#include <cmath>
namespace vs {
VS_FN(arccos) { return Value(std::acos(std::clamp(a[0].num(), -1.0, 1.0))); }
VS_FN(arcsin) { return Value(std::asin(std::clamp(a[0].num(), -1.0, 1.0))); }
VS_FN(point_distance_3d) { double x = a[3].num() - a[0].num(), y = a[4].num() - a[1].num(), z = a[5].num() - a[2].num(); return Value(std::sqrt(x * x + y * y + z * z)); }
VS_FN(draw_line_width_color) { gfx::line((float)a[0].num(), (float)a[1].num(), (float)a[2].num(), (float)a[3].num(), (uint32_t)a[5].i64() & 0xFFFFFF, (uint32_t)a[6].i64() & 0xFFFFFF, (float)g.drawAlpha, (float)a[4].num()); return Value(); }
VS_FN(gpu_set_colorwriteenable) { if (n >= 4) gfx::colorMask(a[0].truthy(), a[1].truthy(), a[2].truthy(), a[3].truthy()); return Value(); }
VS_FN(gpu_set_blendenable) { if (a[0].truthy()) gfx::setBlend(g.blendMode); else gfx::setBlendExt(2, 1); return Value(); }   // sin mezcla = (uno, cero)
VS_FN(gpu_set_alphatestenable) { if (n > 0) gfx::setAlphaTest(a[0].truthy()); return Value(); }   // apaga la mezcla y deja los huecos a la prueba de alfa (stage04)
VS_FN(gpu_set_alphatestref) { if (n > 0) gfx::setAlphaRef(a[0].ival()); return Value(); }
VS_FN(texturegroup_get_textures) { return Value::newArr(); }   // de la precarga se encarga el motor
VS_FN(texture_prefetch) { return Value(); }
VS_FN(os_get_region) { return Value::str("US"); }
VS_FN(steam_get_app_id) { return Value(0.0); }
VS_FN(steam_update) { return Value(); }
VS_FN(steam_shutdown) { return Value(); }
VS_FN(switch_set_cpu_boost_mode) { return Value(); }
VS_FN(switch_get_performance_mode) { return Value(0.0); }
VS_FN(audio_exists) { int k = a[0].ival(); return Value(k >= 0 && (k >= 100000 || k < (int)g.d.sounds.size()) ? 1.0 : 0.0); }
} // namespace vs
