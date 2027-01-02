#include "rr3d.h"
#include <stdlib.h>

Qt q_mul(Qt a, Qt b) { return (Qt){a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z}; }
Qt q_inv(Qt a) { return (Qt){-a.x, -a.y, -a.z, a.w}; }
Qt q_axis(V3 a, float r) { const float s = sinf(r / 2); return (Qt){a.x * s, a.y * s, a.z * s, cosf(r / 2)}; }
Qt q_xyz(float x, float y, float z) { return q_mul(q_mul(q_axis(v3(1, 0, 0), x), q_axis(UP, y)), q_axis(v3(0, 0, 1), z)); }
Qt q_yxz(float x, float y, float z) { return q_mul(q_mul(q_axis(UP, y), q_axis(v3(1, 0, 0), x)), q_axis(v3(0, 0, 1), z)); }
Qt q_basis(V3 x, V3 y, V3 z) {
  const float t = x.x + y.y + z.z; Qt q; float s;
  if (t > 0) { s = .5f / sqrtf(t + 1); q = (Qt){(y.z - z.y) * s, (z.x - x.z) * s, (x.y - y.x) * s, .25f / s}; }
  else if (x.x > y.y && x.x > z.z) { s = 2 * sqrtf(1 + x.x - y.y - z.z); q = (Qt){.25f * s, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s}; }
  else if (y.y > z.z) { s = 2 * sqrtf(1 + y.y - x.x - z.z); q = (Qt){(y.x + x.y) / s, .25f * s, (z.y + y.z) / s, (z.x - x.z) / s}; }
  else { s = 2 * sqrtf(1 + z.z - x.x - y.y); q = (Qt){(z.x + x.z) / s, (z.y + y.z) / s, .25f * s, (x.y - y.x) / s}; }
  return q;
}
Qt q_from(V3 f, V3 u) { f = vunit(f); const V3 x = vunit(vcross(u, f)); return q_basis(x, vcross(f, x), f); }
Qt q_slerp(Qt a, Qt b, float k) {
  float c = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
  if (c < 0) { c = -c; b = (Qt){-b.x, -b.y, -b.z, -b.w}; }
  float p = 1 - k, r = k;
  if (c < .9995f) { const float o = acosf(c), s = sinf(o); p = sinf(p * o) / s; r = sinf(k * o) / s; }
  Qt q = {a.x * p + b.x * r, a.y * p + b.y * r, a.z * p + b.z * r, a.w * p + b.w * r};
  const float l = 1 / sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
  return (Qt){q.x * l, q.y * l, q.z * l, q.w * l};
}
V3 q_rot(Qt q, V3 v) { const V3 u = v3(q.x, q.y, q.z), t = vmul(vcross(u, v), 2); return vadd(vmad(v, t, q.w), vcross(u, t)); }
float rnd(float a, float b) { return a + rand() / (RAND_MAX + 1.0f) * (b - a); }
int rnd_n(int n) { const int i = rand() / (RAND_MAX + 1.0f) * n; return i >= n ? n - 1 : i; }

void node(Node *n, Node *up) { *n = (Node){up, {0, 0, 0}, Q1, {1, 1, 1}}; }
V3 to_world(const Node *n, V3 v) { for (; n; n = n->up) v = vadd(q_rot(n->q, v3(v.x * n->s.x, v.y * n->s.y, v.z * n->s.z)), n->p); return v; }
V3 to_local(const Node *n, V3 v) { if (!n) return v; v = q_rot(q_inv(n->q), vsub(to_local(n->up, v), n->p)); return v3(v.x / n->s.x, v.y / n->s.y, v.z / n->s.z); }
Qt world_q(const Node *n) { Qt q = Q1; for (; n; n = n->up) q = q_mul(n->q, q); return q; }
void hang(Node *n, Node *up) { const V3 p = to_world(n->up, n->p); const Qt q = world_q(n); n->up = up; n->p = to_local(up, p); n->q = up ? q_mul(q_inv(world_q(up)), q) : q; }
