#include "gyjs.h"
#include "gysync.h"
#include "account.h"
#include "audio.h"
#include "net.h"
#include "pack.h"
#include "save.h"
#include "tune.h"
#include "ui.h"
#include "quickjs.h"
#include <malloc.h>
#include <math.h>
#include <ogc/lwp_watchdog.h>
#include <stdlib.h>
#include <string.h>
#define J JSContext *c
#define A JSValueConst self, int n, JSValueConst *v
#define UN JS_UNDEFINED
static JSRuntime *rt; static JSContext *cx; static JSValue f_frame, f_ui, f_answer; char js_err[300]; volatile float js_got; static bool leaving; static Turn turn;
static JSClassID c_node, c_vec, c_mat, c_cv, c_pic, c_geo;
typedef struct { Node n; JSValue self, jmat, ud; } JN;
typedef struct { float own[3], *p; Node *n; JSValue owner; } Vec;
typedef struct { Mat m; JSValue jmap; } JM;
typedef struct { Pic p; float pad; JSValue jcv, ud; } JP;
typedef struct { char k; float p[9]; int n; } JG;
static float F(J, JSValueConst v) { double d = 0; if (JS_VALUE_GET_TAG(v) == JS_TAG_INT) return JS_VALUE_GET_INT(v); JS_ToFloat64(c, &d, v); return d; }
static u32 U(J, JSValueConst v) { u32 u = 0; JS_ToUint32(c, &u, v); return u; }
static float arg(J, int n, JSValueConst *v, int i, float d) { return i < n && !JS_IsUndefined(v[i]) ? F(c, v[i]) : d; }
#define NODE(x) ((JN *)JS_GetOpaque(x, c_node))
#define VEC(x) ((Vec *)JS_GetOpaque(x, c_vec))

// ---------- places ----------
static JSValue vec_new(J, float *p, Node *n, JSValueConst owner) { JSValue o = JS_NewObjectClass(c, c_vec); Vec *q = js_mallocz(c, sizeof *q); q->p = p ? p : q->own; q->n = n; q->owner = p ? JS_DupValue(c, owner) : UN; JS_SetOpaque(o, q); return o; }
static void vec_end(JSRuntime *r, JSValue o) { Vec *q = VEC(o); if (q) { JS_FreeValueRT(r, q->owner); js_free_rt(r, q); } }
static void vec_mark(JSRuntime *r, JSValueConst o, JS_MarkFunc *f) { Vec *q = VEC(o); if (q) JS_MarkValue(r, q->owner, f); }
static JSValue vec_get(J, JSValueConst o, int i) { Vec *q = VEC(o); return q ? JS_NewFloat64(c, q->p[i]) : UN; }
static JSValue vec_set(J, JSValueConst o, JSValueConst v, int i) { Vec *q = VEC(o); if (q) { q->p[i] = F(c, v); if (q->n) q->n->dirty = true; } return UN; }
enum { V_SET, V_COPY, V_ADD, V_SUB, V_MORE, V_TIMES, V_UNIT, V_REFLECT, V_LERP, V_ALL };
static JSValue vec_do(J, A, int what) {
  Vec *q = VEC(self); if (!q) return JS_ThrowTypeError(c, "vec"); float *p = q->p; const float *a = NULL, *b = NULL; if (n && JS_IsObject(v[0])) { Vec *w = VEC(v[0]); if (w) a = w->p; } if (n > 1 && JS_IsObject(v[1])) { Vec *w = VEC(v[1]); if (w) b = w->p; }
  if (what != V_SET && what != V_TIMES && what != V_UNIT && what != V_ALL && !a) return JS_ThrowTypeError(c, "vec arg");
  switch (what) {
    case V_SET: for (int i = 0; i < 3; i++) p[i] = arg(c, n, v, i, 0); break;
    case V_COPY: for (int i = 0; i < 3; i++) p[i] = a[i]; break;
    case V_ADD: for (int i = 0; i < 3; i++) p[i] += a[i]; break;
    case V_SUB: for (int i = 0; i < 3; i++) p[i] -= a[i]; break;
    case V_MORE: { const float k = F(c, v[1]); for (int i = 0; i < 3; i++) p[i] += a[i] * k; break; }
    case V_TIMES: { const float k = F(c, v[0]); for (int i = 0; i < 3; i++) p[i] *= k; break; }
    case V_UNIT: { const float l = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]); if (l > 0) for (int i = 0; i < 3; i++) p[i] /= l; break; }
    case V_REFLECT: { const float d = 2 * (p[0] * a[0] + p[1] * a[1] + p[2] * a[2]); for (int i = 0; i < 3; i++) p[i] -= a[i] * d; break; }
    case V_LERP: { const float k = F(c, v[2]); if (b) for (int i = 0; i < 3; i++) p[i] = a[i] + (b[i] - a[i]) * k; break; }
    case V_ALL: p[0] = p[1] = p[2] = F(c, v[0]); break;
  }
  if (q->n) q->n->dirty = true;
  return JS_DupValue(c, self);
}
static JSValue vec_len(J, A) { const float *p = VEC(self)->p; return JS_NewFloat64(c, sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2])); }
static JSValue vec_clone(J, A) { JSValue o = vec_new(c, NULL, NULL, UN); memcpy(VEC(o)->p, VEC(self)->p, 12); return o; }
static JSValue n_vec(J, A) { JSValue o = vec_new(c, NULL, NULL, UN); for (int i = 0; i < 3; i++) VEC(o)->p[i] = arg(c, n, v, i, 0); return o; }
static const JSCFunctionListEntry VECS[] = {
  JS_CGETSET_MAGIC_DEF("x", vec_get, vec_set, 0), JS_CGETSET_MAGIC_DEF("y", vec_get, vec_set, 1), JS_CGETSET_MAGIC_DEF("z", vec_get, vec_set, 2), JS_CFUNC_MAGIC_DEF("set", 3, vec_do, V_SET), JS_CFUNC_MAGIC_DEF("copy", 1, vec_do, V_COPY),
  JS_CFUNC_MAGIC_DEF("add", 1, vec_do, V_ADD), JS_CFUNC_MAGIC_DEF("sub", 1, vec_do, V_SUB), JS_CFUNC_MAGIC_DEF("addScaledVector", 2, vec_do, V_MORE), JS_CFUNC_MAGIC_DEF("multiplyScalar", 1, vec_do, V_TIMES), JS_CFUNC_MAGIC_DEF("normalize", 0, vec_do, V_UNIT),
  JS_CFUNC_MAGIC_DEF("reflect", 1, vec_do, V_REFLECT), JS_CFUNC_MAGIC_DEF("lerpVectors", 3, vec_do, V_LERP), JS_CFUNC_MAGIC_DEF("setScalar", 1, vec_do, V_ALL), JS_CFUNC_DEF("length", 0, vec_len), JS_CFUNC_DEF("clone", 0, vec_clone)};

// ---------- shapes and groups ----------
static void geo_end(JSRuntime *r, JSValue o) { js_free_rt(r, JS_GetOpaque(o, c_geo)); }
static JSValue n_geo(J, A) { JSValue o = JS_NewObjectClass(c, c_geo); JG *g = js_mallocz(c, sizeof *g); const char *k = JS_ToCString(c, v[0]); g->k = *k; JS_FreeCString(c, k); for (int i = 1; i < n && i < 10; i++) g->p[i - 1] = F(c, v[i]); g->n = n - 1; if (g->k == 't') { g->p[4] = g->p[5] = g->p[6] = 1; g->n = 7; } JS_SetOpaque(o, g); return o; }
static JSValue geo_turn(J, A) { ((JG *)JS_GetOpaque(self, c_geo))->k = 'C'; return JS_DupValue(c, self); }
static JSValue geo_scale(J, A) { JG *g = JS_GetOpaque(self, c_geo); for (int i = 0; i < 3; i++) g->p[4 + i] = F(c, v[i]); return JS_DupValue(c, self); }
static const JSCFunctionListEntry GEOS[] = {JS_CFUNC_DEF("rotateX", 1, geo_turn), JS_CFUNC_DEF("scale", 3, geo_scale)};

static JSValue n_node(J, A) { JSValue o = JS_NewObjectClass(c, c_node); JN *q = js_mallocz(c, sizeof *q); Node *t = node_new(n ? U(c, v[0]) : 0); q->n = *t; free(t); q->n.self = q; q->self = o; q->jmat = q->ud = UN; JS_SetOpaque(o, q); return o; }
static void node_end(JSRuntime *r, JSValue o) {
  JN *q = NODE(o); if (!q) return;
  while (q->n.kid) { JN *k = q->n.kid->self; node_cut(&k->n); JS_FreeValueRT(r, k->self); }
  node_cut(&q->n); if (g3_scene == &q->n) g3_scene = NULL; if (g3_cam == &q->n) g3_cam = NULL;
  JS_FreeValueRT(r, q->jmat); JS_FreeValueRT(r, q->ud); js_free_rt(r, q);
}
static void node_mark(JSRuntime *r, JSValueConst o, JS_MarkFunc *f) { JN *q = NODE(o); if (!q) return; for (Node *k = q->n.kid; k; k = k->next) JS_MarkValue(r, ((JN *)k->self)->self, f); JS_MarkValue(r, q->jmat, f); JS_MarkValue(r, q->ud, f); }
static JSValue node_add_(J, A) { JN *p = NODE(self); for (int i = 0; i < n; i++) { JN *k = JS_IsObject(v[i]) ? NODE(v[i]) : NULL; if (!k) continue; JS_DupValue(c, k->self); const bool was = k->n.par; node_add(&p->n, &k->n); if (was) JS_FreeValue(c, k->self); } return JS_DupValue(c, self); }
static JSValue node_remove(J, A) { JN *p = NODE(self); for (int i = 0; i < n; i++) { JN *k = JS_IsObject(v[i]) ? NODE(v[i]) : NULL; if (k && k->n.par == &p->n) { node_cut(&k->n); JS_FreeValue(c, k->self); } } return UN; }
static JSValue node_kids(J, JSValueConst self) { JN *p = NODE(self); JSValue a = JS_NewArray(c); int i = 0; for (Node *k = p->n.kid; k; k = k->next) JS_SetPropertyUint32(c, a, i++, JS_DupValue(c, ((JN *)k->self)->self)); return a; }
static JSValue node_vec(J, JSValueConst self, int i) { JN *p = NODE(self); if (!p) return UN; if (i == 1) p->n.aimed = false; return vec_new(c, i == 0 ? p->n.pos : i == 1 ? p->n.rot : p->n.scl, &p->n, self); }
static JSValue node_get(J, JSValueConst self, int i) {
  JN *p = NODE(self); if (!p) return UN;
  switch (i) { case 0: return JS_NewBool(c, p->n.vis); case 1: return JS_DupValue(c, p->jmat); case 2: return JS_NewBool(c, p->n.kind == 1); case 3: return JS_NewBool(c, p->n.kind == 2);
    case 4: if (JS_IsUndefined(p->ud)) p->ud = JS_NewObject(c); return JS_DupValue(c, p->ud); case 5: return p->n.par ? JS_DupValue(c, ((JN *)p->n.par->self)->self) : JS_NULL; case 6: return JS_NewInt32(c, p->n.order); }
  return UN;
}
static void wear(J, JN *p) {                       // its material, or six
  for (int i = 0; i < 6; i++) p->n.mat[i] = NULL;
  p->n.mats = 1;
  if (JS_IsArray(c, p->jmat)) { int k = 0; for (; k < 6; k++) { JSValue m = JS_GetPropertyUint32(c, p->jmat, k); JM *q = JS_IsObject(m) ? JS_GetOpaque(m, c_mat) : NULL; p->n.mat[k] = q ? &q->m : NULL; JS_FreeValue(c, m); } p->n.mats = k; }
  else if (JS_IsObject(p->jmat)) { JM *q = JS_GetOpaque(p->jmat, c_mat); p->n.mat[0] = q ? &q->m : NULL; }
}
static JSValue node_set(J, JSValueConst self, JSValueConst v, int i) {
  JN *p = NODE(self); if (!p) return UN;
  if (i == 0) { const bool b = JS_ToBool(c, v); if (b != p->n.vis) { p->n.vis = b; p->n.dirty = true; } }
  else if (i == 1) { JSValue old = p->jmat; p->jmat = JS_DupValue(c, v); wear(c, p); JS_FreeValue(c, old); }
  else if (i == 4) { JS_FreeValue(c, p->ud); p->ud = JS_DupValue(c, v); } else if (i == 6) p->n.order = F(c, v); else if (i == 7) p->n.far = JS_ToBool(c, v);
  return UN;
}
static JSValue n_mesh(J, A) {
  JSValue k = JS_NewInt32(c, 1), o = n_node(c, UN, 1, &k); JN *p = NODE(o); JG *g = JS_GetOpaque(v[0], c_geo); if (!g) return JS_ThrowTypeError(c, "mesh");
  if (n > 1) { p->jmat = JS_DupValue(c, v[1]); wear(c, p); } p->n.geo = geo_get(g->k == 'b' && p->n.mats > 1 ? 'B' : g->k, g->p, g->n); return o;
}
static JSValue node_look(J, A) { JN *p = NODE(self); float t[3]; if (JS_IsObject(v[0])) memcpy(t, VEC(v[0])->p, 12); else for (int i = 0; i < 3; i++) t[i] = arg(c, n, v, i, 0); node_aim(&p->n, t, &p->n == g3_cam); return UN; }
static JSValue node_out(J, A) { JN *p = NODE(self); node_world(&p->n); Vec *q = VEC(v[0]); const MtxP m = p->n.w; const float *s = q->p, a = s[0], b = s[1], d = s[2]; for (int i = 0; i < 3; i++) q->p[i] = m[i][0] * a + m[i][1] * b + m[i][2] * d + m[i][3]; return JS_DupValue(c, v[0]); }
static JSValue node_where(J, A) { JN *p = NODE(self); node_world(&p->n); Vec *q = VEC(v[0]); for (int i = 0; i < 3; i++) q->p[i] = p->n.w[i][3]; return JS_DupValue(c, v[0]); }
static JSValue node_all(J, A) { JSValue r = JS_Call(c, v[0], UN, 1, &self); if (JS_IsException(r)) return r; JS_FreeValue(c, r); for (Node *k = NODE(self)->n.kid, *m; k; k = m) { m = k->next; r = node_all(c, ((JN *)k->self)->self, 1, v); if (JS_IsException(r)) return r; } return UN; }
static JSValue nothing(J, JSValueConst self, JSValueConst v) { return UN; }
static JSValue empty(J, JSValueConst self) { return UN; }
static JSValue idle(J, A) { return UN; }
static const JSCFunctionListEntry NODES[] = {
  JS_CGETSET_MAGIC_DEF("position", node_vec, NULL, 0), JS_CGETSET_MAGIC_DEF("rotation", node_vec, NULL, 1), JS_CGETSET_MAGIC_DEF("scale", node_vec, NULL, 2), JS_CGETSET_MAGIC_DEF("visible", node_get, node_set, 0), JS_CGETSET_MAGIC_DEF("material", node_get, node_set, 1),
  JS_CGETSET_MAGIC_DEF("isMesh", node_get, NULL, 2), JS_CGETSET_MAGIC_DEF("isSprite", node_get, NULL, 3), JS_CGETSET_MAGIC_DEF("userData", node_get, node_set, 4), JS_CGETSET_MAGIC_DEF("parent", node_get, NULL, 5), JS_CGETSET_MAGIC_DEF("renderOrder", node_get, node_set, 6), JS_CGETSET_MAGIC_DEF("far", node_get, node_set, 7),
  JS_CGETSET_DEF("children", node_kids, NULL), JS_CGETSET_DEF("castShadow", empty, nothing), JS_CGETSET_DEF("receiveShadow", empty, nothing), JS_CFUNC_DEF("add", 1, node_add_), JS_CFUNC_DEF("remove", 1, node_remove), JS_CFUNC_DEF("lookAt", 1, node_look),
  JS_CFUNC_DEF("localToWorld", 1, node_out), JS_CFUNC_DEF("getWorldPosition", 1, node_where), JS_CFUNC_DEF("traverse", 1, node_all)};
static JSValue n_world(J, A) { g3_scene = &NODE(v[0])->n; g3_cam = &NODE(v[1])->n; return UN; }

// ---------- materials ----------
static void mat_end(JSRuntime *r, JSValue o) { JM *m = JS_GetOpaque(o, c_mat); if (m) { JS_FreeValueRT(r, m->jmap); js_free_rt(r, m); } }
static void mat_mark(JSRuntime *r, JSValueConst o, JS_MarkFunc *f) { JM *m = JS_GetOpaque(o, c_mat); if (m) JS_MarkValue(r, m->jmap, f); }
static void tint(J, float *o, JSValueConst v) {      // a number, or a Color
  u32 k; if (JS_IsObject(v)) { JSValue x = JS_GetPropertyStr(c, v, "v"); k = U(c, x); JS_FreeValue(c, x); } else if (JS_IsString(v)) { const char *s = JS_ToCString(c, v); k = css_col(s); JS_FreeCString(c, s); } else k = U(c, v) << 8;
  for (int i = 0; i < 3; i++) o[i] = (k >> (24 - i * 8) & 255) / 255.0f;
}
enum { M_COLOR, M_MAP, M_CLEAR, M_OP, M_SIDE, M_EMI, M_EI, M_ROUGH, M_METAL, M_ADD, M_OFF, M_VIS, M_N };
static const char *const MK[] = {"color", "map", "transparent", "opacity", "side", "emissive", "emissiveIntensity", "roughness", "metalness", "blending", "polygonOffset", "visible"};
static JSValue mat_set(J, JSValueConst o, JSValueConst v, int i) {
  JM *q = JS_GetOpaque(o, c_mat); if (!q) return UN; Mat *m = &q->m;
  switch (i) {
    case M_COLOR: tint(c, m->col, v); break; case M_EMI: tint(c, m->emi, v); break; case M_CLEAR: m->clear = JS_ToBool(c, v); break; case M_OP: m->op = fmaxf(0, fminf(1, F(c, v))); break; case M_SIDE: m->both = U(c, v) == 2; break; case M_EI: m->ei = F(c, v); break;
    case M_ROUGH: m->rough = F(c, v); break; case M_METAL: m->metal = F(c, v); break; case M_ADD: m->add = U(c, v) == 2; break; case M_OFF: m->offset = JS_ToBool(c, v); break; case M_VIS: m->hidden = !JS_ToBool(c, v); break;
    case M_MAP: { JP *p = JS_IsObject(v) ? JS_GetOpaque(v, c_pic) : NULL; JSValue old = q->jmap; q->jmap = JS_DupValue(c, v); m->pic = p ? &p->p : NULL; JS_FreeValue(c, old); break; }
  }
  return UN;
}
static JSValue mat_get(J, JSValueConst o, int i) { JM *q = JS_GetOpaque(o, c_mat); if (!q) return UN; switch (i) { case M_MAP: return JS_DupValue(c, q->jmap); case M_OP: return JS_NewFloat64(c, q->m.op); case M_EI: return JS_NewFloat64(c, q->m.ei); } return UN; }
static JSValue n_mat(J, A) {
  JSValue o = JS_NewObjectClass(c, c_mat); JM *q = js_mallocz(c, sizeof *q); q->jmap = UN; q->m = (Mat){.col = {1, 1, 1}, .ei = 1, .op = 1, .rough = 1, .basic = JS_ToBool(c, v[0])}; JS_SetOpaque(o, q);
  if (n > 1 && JS_IsObject(v[1])) for (int i = 0; i < M_N; i++) { JSValue x = JS_GetPropertyStr(c, v[1], MK[i]); if (!JS_IsUndefined(x)) mat_set(c, o, x, i); JS_FreeValue(c, x); }
  return o;
}
#define MS(name, i) JS_CGETSET_MAGIC_DEF(name, mat_get, mat_set, i)
static const JSCFunctionListEntry MATS_[] = {MS("color", M_COLOR), MS("map", M_MAP), MS("transparent", M_CLEAR), MS("opacity", M_OP), MS("side", M_SIDE), MS("emissive", M_EMI), MS("emissiveIntensity", M_EI), MS("roughness", M_ROUGH), MS("metalness", M_METAL), MS("blending", M_ADD), MS("polygonOffset", M_OFF), MS("visible", M_VIS),
  JS_CGETSET_DEF("needsUpdate", empty, nothing), JS_CGETSET_DEF("depthWrite", empty, nothing), JS_CFUNC_DEF("dispose", 0, idle)};

// ---------- canvases ----------
#define CV(x) ((Cv *)JS_GetOpaque(x, c_cv))
static void cv_end(JSRuntime *r, JSValue o) { cv_free(CV(o)); }
static JSValue n_canvas(J, A) { JSValue o = JS_NewObjectClass(c, c_cv); Cv *q = cv_new(U(c, v[0]), U(c, v[1])); if (!q) return JS_ThrowOutOfMemory(c); JS_SetOpaque(o, q); return o; }
typedef struct { char id; Grad g; } JGrad; static JSClassID c_grad;
static void grad_end(JSRuntime *r, JSValue o) { js_free_rt(r, JS_GetOpaque(o, c_grad)); }
static JSValue cv_grad(J, A, int rad) { JSValue o = JS_NewObjectClass(c, c_grad); Grad *g = js_mallocz(c, sizeof *g); float p[6] = {0}; for (int i = 0; i < n && i < 6; i++) p[i] = F(c, v[i]); if (rad) { g->rad = true; g->x0 = p[0]; g->y0 = p[1]; g->r0 = p[2]; g->x1 = p[3]; g->y1 = p[4]; g->r1 = p[5]; } else { g->lin = true; g->x0 = p[0]; g->y0 = p[1]; g->x1 = p[2]; g->y1 = p[3]; } JS_SetOpaque(o, g); return o; }
static JSValue grad_stop(J, A) { Grad *g = JS_GetOpaque(self, c_grad); const char *s = JS_ToCString(c, v[1]); if (g->n < 8) { g->at[g->n] = F(c, v[0]); g->c[g->n++] = css_col(s); } JS_FreeCString(c, s); return UN; }
static const JSCFunctionListEntry GRADS[] = {JS_CFUNC_DEF("addColorStop", 2, grad_stop)};
enum { S_FILL, S_LINE, S_LW, S_FONT, S_ALIGN, S_BASE, S_GLOW, S_BLUR, S_GA, S_OP };
static JSValue cv_set(J, JSValueConst o, JSValueConst v, int i) {
  Cv *q = CV(o); if (!q) return UN; CvSt *s = &q->s;
  if (i == S_FILL || i == S_LINE) { Paint *p = i == S_FILL ? &s->fill : &s->line; if (JS_IsObject(v)) { Grad *g = JS_GetOpaque(v, c_grad); if (g) p->g = *g; } else { const char *t = JS_ToCString(c, v); p->g.lin = p->g.rad = false; p->col = css_col(t); JS_FreeCString(c, t); } return UN; }
  if (i == S_LW) s->lw = F(c, v); else if (i == S_BLUR) s->blur = F(c, v); else if (i == S_GA) s->ga = F(c, v);
  else { const char *t = JS_ToCString(c, v); if (i == S_FONT) cv_font(q, t); else if (i == S_ALIGN) s->al = *t == 'c' ? 1 : *t == 'r' || *t == 'e' ? 2 : 0; else if (i == S_BASE) s->base = *t == 'm'; else if (i == S_GLOW) s->glow = css_col(t); else if (i == S_OP) s->out = !strcmp(t, "destination-out"); JS_FreeCString(c, t); }
  return UN;
}
static JSValue cv_wh(J, JSValueConst o, int i) { Cv *q = CV(o); return JS_NewInt32(c, i ? q->h : q->w); }
enum { C_BEGIN, C_MOVE, C_LINE, C_CLOSE, C_ARC, C_ARCTO, C_FILL, C_STROKE, C_RECT, C_RECTL, C_CLR, C_SHIFT, C_TURN, C_SCALE, C_SAVE, C_BACK };
static JSValue cv_do(J, A, int what) {
  Cv *q = CV(self); float p[6]; if (!q) return JS_ThrowTypeError(c, "canvas"); for (int i = 0; i < 6; i++) p[i] = i < n ? F(c, v[i]) : 0;
  switch (what) {
    case C_BEGIN: cv_begin(); break; case C_MOVE: cv_move(q, p[0], p[1]); break; case C_LINE: cv_line(q, p[0], p[1]); break; case C_CLOSE: cv_close(); break; case C_ARC: cv_arc(q, p[0], p[1], p[2], p[3], p[4], n > 5 && JS_ToBool(c, v[5])); break; case C_ARCTO: cv_arc_to(q, p[0], p[1], p[2], p[3], p[4]); break;
    case C_FILL: cv_fill(q); break; case C_STROKE: cv_stroke(q); break; case C_RECT: cv_rect(q, p[0], p[1], p[2], p[3]); break; case C_RECTL: cv_rect_line(q, p[0], p[1], p[2], p[3]); break; case C_CLR: cv_clear(q, p[0], p[1], p[2], p[3]); break;
    case C_SHIFT: cv_shift(q, p[0], p[1]); break; case C_TURN: cv_turn(q, p[0]); break; case C_SCALE: cv_scale(q, p[0], p[1]); break; case C_SAVE: cv_save(q); break; case C_BACK: cv_back(q); break;
  }
  return UN;
}
static JSValue cv_say(J, A, int line) { const char *s = JS_ToCString(c, v[0]); cv_text(CV(self), s, F(c, v[1]), F(c, v[2]), line); JS_FreeCString(c, s); return UN; }
static JSValue cv_measure(J, A) { const char *s = JS_ToCString(c, v[0]); JSValue o = JS_NewObject(c); JS_SetPropertyStr(c, o, "width", JS_NewFloat64(c, cv_width(CV(self), s))); JS_FreeCString(c, s); return o; }
static JSValue cv_dashes(J, A) { CvSt *s = &CV(self)->s; for (int i = 0; i < 2; i++) { JSValue x = JS_GetPropertyUint32(c, v[0], i); s->dash[i] = JS_IsUndefined(x) ? 0 : F(c, x); JS_FreeValue(c, x); } return UN; }
#define CS(name, i) JS_CGETSET_MAGIC_DEF(name, cv_wh, cv_set, i)
#define CF(name, i) JS_CFUNC_MAGIC_DEF(name, 0, cv_do, i)
static const JSCFunctionListEntry CVS[] = {JS_CGETSET_MAGIC_DEF("width", cv_wh, NULL, 0), JS_CGETSET_MAGIC_DEF("height", cv_wh, NULL, 1), CS("fillStyle", S_FILL), CS("strokeStyle", S_LINE), CS("lineWidth", S_LW), CS("font", S_FONT), CS("textAlign", S_ALIGN), CS("textBaseline", S_BASE), CS("shadowColor", S_GLOW), CS("shadowBlur", S_BLUR), CS("globalAlpha", S_GA), CS("globalCompositeOperation", S_OP),
  CF("beginPath", C_BEGIN), CF("moveTo", C_MOVE), CF("lineTo", C_LINE), CF("closePath", C_CLOSE), CF("arc", C_ARC), CF("arcTo", C_ARCTO), CF("fill", C_FILL), CF("stroke", C_STROKE), CF("fillRect", C_RECT), CF("strokeRect", C_RECTL), CF("clearRect", C_CLR), CF("translate", C_SHIFT), CF("rotate", C_TURN), CF("scale", C_SCALE), CF("save", C_SAVE), CF("restore", C_BACK),
  JS_CFUNC_MAGIC_DEF("fillText", 3, cv_say, 0), JS_CFUNC_MAGIC_DEF("strokeText", 3, cv_say, 1), JS_CFUNC_DEF("measureText", 1, cv_measure), JS_CFUNC_DEF("setLineDash", 1, cv_dashes), JS_CFUNC_MAGIC_DEF("createLinearGradient", 4, cv_grad, 0), JS_CFUNC_MAGIC_DEF("createRadialGradient", 6, cv_grad, 1)};

static void pic_end(JSRuntime *r, JSValue o) { JP *p = JS_GetOpaque(o, c_pic); if (p) { JS_FreeValueRT(r, p->jcv); JS_FreeValueRT(r, p->ud); js_free_rt(r, p); } }
static void pic_mark(JSRuntime *r, JSValueConst o, JS_MarkFunc *f) { JP *p = JS_GetOpaque(o, c_pic); if (p) { JS_MarkValue(r, p->jcv, f); JS_MarkValue(r, p->ud, f); } }
static JSValue n_pic(J, A) { JSValue o = JS_NewObjectClass(c, c_pic); JP *p = js_mallocz(c, sizeof *p); p->p = (Pic){CV(v[0]), 1, 1}; p->jcv = JS_DupValue(c, v[0]); p->ud = UN; JS_SetOpaque(o, p); return o; }
static JSValue pic_clone(J, A) { JP *p = JS_GetOpaque(self, c_pic); return n_pic(c, UN, 1, &p->jcv); }
static JSValue pic_repeat(J, JSValueConst self) { JP *p = JS_GetOpaque(self, c_pic); return vec_new(c, &p->p.rx, NULL, self); }
static JSValue pic_wrap(J, JSValueConst self, JSValueConst v) { JP *p = JS_GetOpaque(self, c_pic); p->p.cv->wrap = true; return UN; }
static JSValue pic_ud(J, JSValueConst self) { return JS_DupValue(c, ((JP *)JS_GetOpaque(self, c_pic))->ud); }
static JSValue pic_ud_set(J, JSValueConst self, JSValueConst v) { JP *p = JS_GetOpaque(self, c_pic); JS_FreeValue(c, p->ud); p->ud = JS_DupValue(c, v); return UN; }
static const JSCFunctionListEntry PICS[] = {JS_CFUNC_DEF("clone", 0, pic_clone), JS_CGETSET_DEF("repeat", pic_repeat, NULL), JS_CGETSET_DEF("wrapS", empty, pic_wrap), JS_CGETSET_DEF("wrapT", empty, pic_wrap), JS_CGETSET_DEF("needsUpdate", empty, nothing), JS_CGETSET_DEF("userData", pic_ud, pic_ud_set), JS_CFUNC_DEF("dispose", 0, idle)};

// ---------- the panels: everything flat ----------
static JSValue n_rect(J, A) { const float r = arg(c, n, v, 6, 0), x = F(c, v[0]), y = F(c, v[1]), w = F(c, v[2]), h = F(c, v[3]); const u32 a = U(c, v[4]), b = n > 5 && !JS_IsUndefined(v[5]) ? U(c, v[5]) : a; if (r > 0) rrect(x, y, w, h, r, a, b); else if (a == b) rect(x, y, w, h, a); else vgrad(x, y, w, h, a, b); return UN; }
static JSValue n_line(J, A) {                       // round the edge: x y w h radius thickness colour
  const float x = F(c, v[0]), y = F(c, v[1]), w = F(c, v[2]), h = F(c, v[3]), t = F(c, v[5]); float r = F(c, v[4]), p[41][2]; int k = 0; if (r > w / 2) r = w / 2; if (r > h / 2) r = h / 2; const int q = r > 14 ? 9 : 5;
  for (int i = 0; i < 4; i++) for (int j = 0; j < q; j++) { const float a = (i * (q - 1) + j) * 1.5707963f / (q - 1), cx = i == 0 || i == 3 ? x + w - r : x + r, cy = i < 2 ? y + h - r : y + r; p[k][0] = cx + cosf(a) * r; p[k++][1] = cy + sinf(a) * r; }
  p[k][0] = p[0][0]; p[k++][1] = p[0][1]; stroke(p, k, t, U(c, v[6]), NULL); return UN;
}
static JSValue n_disc(J, A) { circle(F(c, v[0]), F(c, v[1]), F(c, v[2]), U(c, v[3])); return UN; }
static JSValue n_dots(J, A) { const int k = U(c, v[3]); const float r = F(c, v[2]); for (int i = 0; i < k; i++) { const float t = i * 6.2831853f / k; circle(F(c, v[0]) + cosf(t) * r, F(c, v[1]) + sinf(t) * r, F(c, v[4]), U(c, v[5])); } return UN; }
static JSValue n_grad(J, A) { grad4(F(c, v[0]), F(c, v[1]), F(c, v[2]), F(c, v[3]), U(c, v[4]), U(c, v[5]), U(c, v[6]), U(c, v[7])); return UN; }
static JSValue n_text(J, A) { const char *s = JS_ToCString(c, v[6]); const int al = F(c, v[4]); text(U(c, v[0]) ? FX : FY, F(c, v[1]), F(c, v[2]), F(c, v[3]), al, U(c, v[5]), s); JS_FreeCString(c, s); return UN; }
static JSValue n_wide(J, A) { const char *s = JS_ToCString(c, v[2]); const float w = text_w(U(c, v[0]) ? FX : FY, F(c, v[1]), s); JS_FreeCString(c, s); return JS_NewFloat64(c, w); }
static JSValue n_wrap(J, A) { const char *s = JS_ToCString(c, v[7]); const int l = text_wrap(FY, F(c, v[0]), F(c, v[1]), F(c, v[2]), F(c, v[3]), F(c, v[4]), U(c, v[5]), U(c, v[6]), s); JS_FreeCString(c, s); return JS_NewInt32(c, l); }
static JSValue n_lines(J, A) { const char *s = JS_ToCString(c, v[2]); const int l = text_lines(FY, F(c, v[0]), F(c, v[1]), s); JS_FreeCString(c, s); return JS_NewInt32(c, l); }
static JSValue n_hot(J, A) { float g = 1; bool h = false; const float x = F(c, v[0]), y = F(c, v[1]), w = F(c, v[2]), e = F(c, v[3]); const bool b = ui_hot(x, y, w, e, &g, &h); h |= ui_over(x, y, w, e) != 0; return JS_NewInt32(c, b * 2 + h); }
static JSValue n_over(J, A) { return JS_NewBool(c, ui_over(F(c, v[0]), F(c, v[1]), F(c, v[2]), F(c, v[3])) != 0); }
static Tex emo;
static JSValue n_emo(J, A) { const int i = emoji_at(U(c, v[0])), per = emo.w / 64; if (i < 0) return JS_FALSE; const float x = F(c, v[1]), y = F(c, v[2]), s = F(c, v[3]) / 2, p[4][2] = {{x - s, y - s}, {x + s, y - s}, {x + s, y + s}, {x - s, y + s}}; tex_part(&emo, (float (*)[2])p, i % per * 64.f / emo.w, i / per * 64.f / emo.h, (i % per + 1) * 64.f / emo.w, (i / per + 1) * 64.f / emo.h, 0xffffff00u | (u32)(arg(c, n, v, 4, 1) * 255)); return JS_TRUE; }
static JSValue n_has(J, A) { return JS_NewInt32(c, emoji_at(U(c, v[0]))); }
static JSValue n_clip(J, A) { gfx_clip(F(c, v[0]), F(c, v[1])); return UN; }
static JSValue n_clipx(J, A) { gfx_clip_x(F(c, v[0]), F(c, v[1])); return UN; }
static JSValue n_push(J, A) { if (n) gfx_push(F(c, v[0]), F(c, v[1]), F(c, v[2]), F(c, v[3])); else gfx_pop(); return UN; }
static JSValue n_first(J, A, int what) { if (what == 0) ui_first(); else if (what == 1) ui_refocus(); else if (what == 2) ui_nav(JS_ToBool(c, v[0])); else if (what == 3) ui_block(JS_ToBool(c, v[0])); return UN; }
// ---------- the rest of the Wii ----------
static JSValue n_sfx(J, A) { const char *s = JS_ToCString(c, v[0]); pack_sfx(s, F(c, v[1])); JS_FreeCString(c, s); return UN; }
static double score(int which, Loop *l) {          // the page's lounge music: two, five, one, with a walking bass and brushes
  static const u8 CH[4][4] = {{50, 53, 57, 60}, {43, 47, 50, 53}, {48, 52, 55, 59}, {45, 49, 52, 55}}, BASS[4][4] = {{38, 41, 45, 44}, {43, 47, 50, 49}, {36, 40, 43, 42}, {45, 43, 41, 40}};
  const double beat = 60 / 92.0 / 2; if (!l) return 64 * beat;
#define HZ(m) (440 * powf(2, ((m) - 69) / 12.0f))
  for (int s = 0; s < 64; s++) {
    const int bar = s / 8 % 4, b = s % 8; const double t = s * beat;
    if (b % 2 == 0) tune_note(l, t, &(Note){N_TRI, HZ(BASS[bar][b / 2]), beat * 1.8, .16f, .02f, 1e-4f, 0, 0, 1400});
    if (b == 0 || b == 5) for (int i = 0; i < 4; i++) tune_note(l, t, &(Note){N_SINE, HZ(CH[bar][i] + 12), beat * (b == 0 ? 3.5 : 2.5), .035f, .02f, 1e-4f});
    if (b == 2 || b == 6) tune_note(l, t, &(Note){N_HAT, 4000, .12f, .035f, 0, 2e-3f});
    if (s * 7 % 13 < 3 && b % 2 == 1) tune_note(l, t, &(Note){N_TRI, HZ(CH[bar][s * 5 % 4] + 24), beat * 1.5, .03f, .02f, 1e-4f, 0, 0, 1400});
  }
  return 64 * beat;
}
static JSValue n_music(J, A) { tune(JS_ToBool(c, v[0]) ? score : NULL, 0); return UN; }
static JSValue n_keep(J, A) { size_t l; const char *s = JS_ToCStringLen(c, &l, v[0]); if (s) gys_keep(s, l); JS_FreeCString(c, s); return UN; }
static JSValue n_kept(J, A) { const char *s = gys_kept(); return s ? JS_NewString(c, s) : JS_NULL; }
static void answered(int status, json_t *out, int tag) { if (!cx) return; char *s = out ? json_dumps(out, JSON_COMPACT) : NULL; if (!JS_IsUndefined(f_answer)) { JSValue a[2] = {JS_NewInt32(cx, status), JS_NewString(cx, s ? s : "null")}, f = f_answer; f_answer = UN; JS_UpdateStackTop(rt); JS_FreeValue(cx, JS_Call(cx, f, UN, 2, a)); JS_FreeValue(cx, f); JS_FreeValue(cx, a[1]); } free(s); }
static JSValue n_ask(J, A) { const char *p = JS_ToCString(c, v[0]); const bool ok = JS_IsUndefined(f_answer) && net_ask("GET", p, false, NULL, answered, 0); if (ok) f_answer = JS_DupValue(c, v[1]); JS_FreeCString(c, p); return JS_NewBool(c, ok); }
static JSValue n_me(J, A) { return JS_NewString(c, signed_in() ? save.name : ""); }
static JSValue n_leave(J, A) { leaving = true; return UN; }
static JSValue n_got(J, A) { js_got = F(c, v[0]); return UN; }
static JSValue n_now(J, A) { return JS_NewFloat64(c, ticks_to_microsecs(gettime()) / 1000.0); }
static JSValue n_log(J, A) {
#ifdef TRACE
  for (int i = 0; i < n; i++) { const char *s = JS_ToCString(c, v[i]); SYS_Report("GYLA %s\n", s ? s : "?"); JS_FreeCString(c, s); }
#endif
  return UN;
}
static JSValue n_view(J, A) { View *V = &g3_view; V->floor = JS_ToBool(c, v[0]); V->lift = F(c, v[1]); V->spot_on = F(c, v[2]); for (int i = 0; i < 3; i++) V->spot[i] = VEC(v[3])->p[i]; return UN; }
static JSValue n_screen(J, A) { float x, y; if (!g3_spot(VEC(v[0])->p, &x, &y)) return JS_NULL; JSValue a = JS_NewArray(c); JS_SetPropertyUint32(c, a, 0, JS_NewFloat64(c, x)); JS_SetPropertyUint32(c, a, 1, JS_NewFloat64(c, y)); return a; }
static JSValue n_ray(J, A) { float o[3], d[3]; g3_ray(F(c, v[0]), F(c, v[1]), o, d); JSValue a = JS_NewArray(c); for (int i = 0; i < 6; i++) JS_SetPropertyUint32(c, a, i, JS_NewFloat64(c, i < 3 ? o[i] : d[i - 3])); return a; }
static JSValue n_css(J, A) { const char *s = JS_ToCString(c, v[0]); const u32 k = css_col(s); JS_FreeCString(c, s); return JS_NewUint32(c, k); }
static JSValue n_rumble(J, A) { rumble(0, U(c, v[0])); return UN; }
#define NF(name, k, f) JS_CFUNC_DEF(name, k, f)
static const JSCFunctionListEntry HOST[] = {NF("vec", 3, n_vec), NF("geo", 9, n_geo), NF("node", 1, n_node), NF("mesh", 2, n_mesh), NF("mat", 2, n_mat), NF("canvas", 2, n_canvas), NF("pic", 1, n_pic), NF("world", 2, n_world), NF("rect", 7, n_rect), NF("line", 7, n_line), NF("disc", 4, n_disc), NF("grad", 8, n_grad), NF("dots", 6, n_dots), NF("text", 7, n_text), NF("wide", 3, n_wide), NF("wrap", 8, n_wrap), NF("lines", 3, n_lines), NF("hot", 4, n_hot), NF("over", 4, n_over), NF("emo", 5, n_emo), NF("has", 1, n_has), NF("clip", 2, n_clip), NF("clipx", 2, n_clipx), NF("push", 4, n_push),
  JS_CFUNC_MAGIC_DEF("first", 0, n_first, 0), JS_CFUNC_MAGIC_DEF("refocus", 0, n_first, 1), JS_CFUNC_MAGIC_DEF("nav", 1, n_first, 2), JS_CFUNC_MAGIC_DEF("block", 1, n_first, 3), NF("sfx", 2, n_sfx), NF("music", 1, n_music), NF("keep", 1, n_keep), NF("kept", 0, n_kept), NF("ask", 2, n_ask), NF("me", 0, n_me), NF("leave", 0, n_leave), NF("got", 1, n_got), NF("now", 0, n_now), NF("log", 1, n_log), NF("view", 4, n_view), NF("screen", 1, n_screen), NF("ray", 2, n_ray), NF("css", 1, n_css), NF("rumble", 1, n_rumble)};

// ---------- running it ----------
static void oops(const char *where) {
  JSValue e = JS_GetException(cx); const char *s = JS_ToCString(cx, e); JSValue st = JS_GetPropertyStr(cx, e, "stack"); const char *t = JS_ToCString(cx, st);
  snprintf(js_err, sizeof js_err, "%s: %s", where, s ? s : "?"); SYS_Report("GYLA ERROR %s\n%s\n", js_err, t ? t : ""); JS_FreeCString(cx, s); JS_FreeCString(cx, t); JS_FreeValue(cx, st); JS_FreeValue(cx, e);
}
static void jobs(void) { JSContext *k; for (int i = 0; i < 400; i++) { const int r = JS_ExecutePendingJob(rt, &k); if (r < 0) oops("later"); if (r <= 0) break; } }
static void cls(JSClassID *id, const char *name, void (*end)(JSRuntime *, JSValue), void (*mark)(JSRuntime *, JSValueConst, JS_MarkFunc *), const JSCFunctionListEntry *f, int n) {
  JS_NewClassID(id); JSClassDef d = {name, .finalizer = end, .gc_mark = mark}; JS_NewClass(rt, *id, &d); JSValue p = JS_NewObject(cx); if (f) JS_SetPropertyFunctionList(cx, p, f, n); JS_SetClassProto(cx, *id, p);
}
#define CLS(id, name, end, mark, list) cls(&id, name, end, mark, list, sizeof list / sizeof *list)
bool js_open(const char *code, int len) {
  js_err[0] = 0; js_got = 0; leaving = false;
  if (!cv_setup() || !pack_tex(&emo, "emoji")) return false;
  rt = JS_NewRuntime(); if (!rt) return false;
  JS_UpdateStackTop(rt); JS_SetMaxStackSize(rt, 200 * 1024); JS_SetGCThreshold(rt, (size_t)-1);      // tidying up waits for a quiet moment
  cx = JS_NewContext(rt); f_frame = f_ui = f_answer = UN; if (!cx) return false;
  CLS(c_vec, "Vec", vec_end, vec_mark, VECS); CLS(c_geo, "Geo", geo_end, NULL, GEOS); CLS(c_node, "Node", node_end, node_mark, NODES); CLS(c_mat, "Mat", mat_end, mat_mark, MATS_); CLS(c_cv, "Canvas", cv_end, NULL, CVS); CLS(c_grad, "Gradient", grad_end, NULL, GRADS); CLS(c_pic, "Pic", pic_end, pic_mark, PICS);
  JSValue g = JS_GetGlobalObject(cx), h = JS_NewObject(cx); JS_SetPropertyFunctionList(cx, h, HOST, sizeof HOST / sizeof *HOST); JS_SetPropertyStr(cx, h, "W", JS_NewFloat64(cx, gW)); JS_SetPropertyStr(cx, h, "VEC", JS_GetClassProto(cx, c_vec)); JS_SetPropertyStr(cx, g, "N", h);
  g3_open();
  JSValue r = JS_Eval(cx, code, len, "gyla.js", 0); const bool ok = !JS_IsException(r); if (!ok) oops("start"); JS_FreeValue(cx, r);
#ifdef TRACE
  static const char TEST[] = "let tI=-1,tA=0,tT=0,tN=0;const F0=globalThis.FRAME;const tGo=d=>{TW.length=0;camTween=null;roundOpen=busy=false;if(menu)hideMenus();$('top').hidden=false;mode='floor';if(cur&&cur.leave)cur.leave();cur=null;tI=(tI+d+GAMES.length)%GAMES.length;enterGame(GAMES[tI]);TW.forEach(w=>{w.t=w.dur});N.log('at '+tI+' '+GAMES[tI].id);};"
    "globalThis.FRAME=(dt,x,y,p,down,held,...r)=>{if(held&1024){if(down&8)tGo(1);if(down&4)tGo(-1);if(down&32){tA=1-tA;N.log('auto '+tA);}if(down&16){save.stress=0;save.money=80000;N.log('reset');}if(down&1){save.money=0;save.stress=99;N.log('broke');}if(down&128)save.money=100;if(down&2)save.stress=100;if(down&64){save.money=-2000;N.log('debt');}down=held=0;}"
    "if(tA&&cur&&!camTween){save.stress=0;if(save.money<30000)save.money=80000;tT+=dt;const e=[...$('gpBets').all(k=>k.onclick&&!k.disabled),...$('gpCtl').all(k=>k.onclick&&!k.disabled)],go=$('gpCtl').all(k=>k.c.has('go')&&!k.disabled);if(!busy&&tT>.25){tT=0;const s=$('gpCtl').all(k=>k.cards)[0];if(s&&roundOpen&&Math.random()<.5)s.cards.forEach(c=>c.k=1);const b=go.length&&Math.random()<.6?go[0]:e[Math.floor(Math.random()*e.length)];if(b&&!/All in/.test(b.t))b.onclick({});}"
    "const k=tN;if(!roundOpen&&!busy&&save.rounds-tN>=2&&tA){tN=save.rounds;tGo(1);}}if(tA)for(let i=0;i<4;i++)F0(.05,x,y,p,0,0,...r);return F0(dt,x,y,p,down,held,...r);};";
  if (ok) { JSValue q = JS_Eval(cx, TEST, sizeof TEST - 1, "test", 0); if (JS_IsException(q)) oops("test"); JS_FreeValue(cx, q); }
#endif
  if (ok) { jobs(); f_frame = JS_GetPropertyStr(cx, g, "FRAME"); f_ui = JS_GetPropertyStr(cx, g, "UI"); }
  JS_FreeValue(cx, g); js_got = 1;
#ifdef TRACE
  JSMemoryUsage m; JS_ComputeMemoryUsage(rt, &m); SYS_Report("GYLA memory %d in %d, %d objects, err '%s'\n", (int)m.malloc_size, (int)m.malloc_count, (int)m.obj_count, js_err);
#endif
  return ok && g3_scene && g3_cam;
}
bool js_frame(const Turn *t) {
  JS_UpdateStackTop(rt); turn = *t;
  const double a[9] = {t->dt, t->x, t->y, t->ptr, t->down, t->held, t->repeat, t->sx, t->sy}; JSValue v[9]; for (int i = 0; i < 9; i++) v[i] = JS_NewFloat64(cx, a[i]);
  JSValue r = JS_Call(cx, f_frame, UN, 9, v); if (JS_IsException(r)) oops("frame"); JS_FreeValue(cx, r); jobs();
  return !leaving;
}
void js_ui(void) { JS_UpdateStackTop(rt); JSValue r = JS_Call(cx, f_ui, UN, 0, NULL); if (JS_IsException(r)) oops("ui"); JS_FreeValue(cx, r); jobs(); }
void js_tidy(void) { JS_UpdateStackTop(rt); JS_RunGC(rt); }
void js_close(void) {
  if (!rt) return;
  JS_UpdateStackTop(rt); if (cx) { JS_FreeValue(cx, f_frame); JS_FreeValue(cx, f_ui); JS_FreeValue(cx, f_answer); JSContext *k = cx; cx = NULL; JS_FreeContext(k); }
  JS_FreeRuntime(rt); rt = NULL; g3_scene = g3_cam = NULL; g3_close();
}
#ifdef TRACE
void js_count(void) { JSMemoryUsage m; JS_ComputeMemoryUsage(rt, &m); SYS_Report("code's memory %d KB, %d objects, %d texts\n", (int)(m.malloc_size / 1024), (int)m.obj_count, (int)m.str_count); }
#endif
