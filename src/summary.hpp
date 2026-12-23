#pragma once
#include <ctime>
const int cyan = 0x65dafa, muted = 0x9cb6cf, amber = 0xffc267;
string titleFor(int t) {
  string names[] = {tr("Inicio", "Home"),        tr("Favoritos", "Favorites"),
                    tr("Controles", "Controls"), tr("Energía", "Energy"),
                    tr("Clima", "Climate"),      tr("Todo", "All")};
  return names[t];
}
string slotName(int k) {
  string names[] = {
      "Solar",           tr("Batería", "Battery"),  tr("Casa", "Home"),
      tr("Red", "Grid"), tr("Vehículo", "Vehicle"), tr("Exterior", "Outside")};
  return names[k];
}
void nav() {
  img({26, 665, 316, 72}, {12, 8, 251, 57});
  for (int n = 0; n < TabCount; n++) {
    int x = 275 + n * 149;
    rect(x, 18, 142, 47, dash.tab == n ? mint : 0x102440, 14);
    label(x + 17, 49, titleFor(n), 21, 120, dash.tab == n ? navy : white);
  }
}
void quad(SDL_Point a, SDL_Point b, SDL_Point c, SDL_Point d, int fill,
          int edge) {
  SDL_Point pts[] = {a, b, c, d, a};
  int top = a.y, bottom = a.y;
  for (auto p : pts) {
    top = std::min(top, p.y);
    bottom = std::max(bottom, p.y);
  }
  color(fill);
  for (int y = top; y < bottom; y++) {
    int lo = 2000, hi = -1;
    for (int k = 0; k < 4; k++) {
      auto u = pts[k], v = pts[k + 1];
      if ((u.y <= y) == (v.y <= y))
        continue;
      int x = u.x + (v.x - u.x) * (y - u.y) / (v.y - u.y);
      lo = std::min(lo, x);
      hi = std::max(hi, x);
    }
    if (lo <= hi)
      SDL_RenderDrawLine(r, lo, y, hi, y);
  }
  color(edge);
  SDL_RenderDrawLines(r, pts, 5);
}
void house(int active) {
  auto p = [](int u, int v, int z) -> SDL_Point {
    return {575 + u - v, 379 + (u + v) * 38 / 100 - z * 84 / 100};
  };
  auto tile = [&](int u, int v, int w, int h, int z, int col, int border) {
    quad(p(u, v, z), p(u + w, v, z), p(u + w, v + h, z), p(u, v + h, z), col,
         border);
  };
  auto block = [&](int u, int v, int w, int h, int z, int height, int front,
                   int side, int top) {
    int t = z + height;
    quad(p(u, v + h, z), p(u + w, v + h, z), p(u + w, v + h, t), p(u, v + h, t),
         front, 0x5698bf);
    quad(p(u + w, v, z), p(u + w, v + h, z), p(u + w, v + h, t), p(u + w, v, t),
         side, 0x5698bf);
    tile(u, v, w, h, t, top, 0x9ddff6);
  };
  tile(-110, -185, 230, 365, -14, 0x0d3557, 0x268fd2);
  if (!dash.inside) {
    tile(-98, -182, 207, 96, -12, 0x167965, 0x2ec59e);
    block(-85, -85, 170, 205, -10, 69, 0xbad7ed, 0x6184ae, 0xe1f2ff);
    block(-86, -56, 146, 176, 59, 68, 0xe3f1ff, 0x87a9cb, 0xe1bda0);
    for (int i = 0; i < 3; i++) {
      int u = -75 + i * 44;
      quad(p(u, 121, 73), p(u + 36, 121, 73), p(u + 36, 121, 112),
           p(u, 121, 112), active ? amber : 0x356495, 0x244565);
    }
    quad(p(-62, 121, -10), p(-18, 121, -10), p(-18, 121, 41), p(-62, 121, 41),
         0x10437a, 0x295784);
    quad(p(2, 121, 10), p(62, 121, 10), p(62, 121, 44), p(2, 121, 44),
         active ? amber : 0x356495, 0x988476);
  }
}
#include "automatic.hpp"
#include "holo.hpp"
void summary() { drawHolo(); }
