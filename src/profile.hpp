#pragma once
#include <cmath>
#include <map>
struct Shape {
  string style, room, text;
  int color, panel;
  bool fill;
  vector<SDL_Point> pts;
};
struct Zone {
  string id, ac, light, media, ev, appliance;
  vector<string> sensors, modes;
};
struct Holo {
  bool active = false;
  vector<Shape> views[2];
  vector<Zone> rooms;
  vector<string> panels, people, metrics;
  string smoke;
  void load(const string &path) {
    *this = Holo{};
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() > 524288)
      return;
    in.seekg(0);
    try {
      auto j = J::parse(in, [](int depth, J::parse_event_t, const J &) {
        if (depth > 14)
          throw std::runtime_error("depth");
        return true;
      });
      if (j.at("version") != 1)
        return;
      Holo h;
      h.panels = j.at("panels").get<vector<string>>();
      h.people = j.at("people").get<vector<string>>();
      h.metrics = j.at("metrics").get<vector<string>>();
      h.smoke = str(j, "smoke");
      if (h.panels.size() != 10 || h.metrics.size() != 6 ||
          h.people.size() > 64 || j.at("rooms").size() > 64)
        return;
      for (auto &z : j.at("rooms")) {
        Zone u{str(z, "id"), str(z, "c"), str(z, "l"), str(z, "m"),
               str(z, "t"),  "",          {},          {}};
        if (z.contains("s"))
          u.sensors = z.at("s").get<vector<string>>();
        if (z.contains("a")) {
          u.appliance = z.at("a").at(0).get<string>();
          u.modes = z.at("a").at(1).get<vector<string>>();
        }
        h.rooms.push_back(u);
      }
      for (int i = 0; i < 2; i++) {
        for (auto &z : j.at(i ? "interior" : "exterior")) {
          Shape s{str(z, "style"),
                  str(z, "room"),
                  str(z, "text"),
                  z.at("color").get<int>(),
                  z.value("panel", -1),
                  z.at("fill").get<bool>(),
                  {}};
          if (s.panel < -1 || s.panel >= 10 || s.color < 0 ||
              s.color > 0xffffff || s.text.size() > 100)
            return;
          for (auto &p : z.at("points")) {
            int x = p.at(0).get<int>(), y = p.at(1).get<int>();
            if (x < 275 || x > 865 || y < 72 || y > 600)
              return;
            s.pts.push_back({x, y});
          }
          if (s.pts.empty() || s.pts.size() > 64 || h.views[i].size() >= 512)
            return;
          h.views[i].push_back(std::move(s));
        }
        if (h.views[i].empty())
          return;
      }
      *this = std::move(h);
    } catch (const std::exception &) {
    }
  }
  void match(const Items &all) {
    active = false;
    int n = 0;
    for (auto &id : panels)
      for (auto &e : all)
        if (e.id == id) {
          ++n;
          break;
        }
    active = n >= 2;
  }
} holo;
