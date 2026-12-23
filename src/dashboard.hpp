#pragma once
#include "api.hpp"
#include <cctype>
#include <sstream>
#include <unordered_map>
enum Tab {
  Summary,
  Favorites,
  Controls,
  Energy,
  Climate,
  Everything,
  TabCount
};
inline string normalized(string v) {
  for (auto &c : v)
    c = std::tolower((unsigned char)c);
  for (auto [a, b] : {std::pair{"á", "a"},
                      {"é", "e"},
                      {"í", "i"},
                      {"ó", "o"},
                      {"ú", "u"},
                      {"ñ", "n"},
                      {"ü", "u"},
                      {"Á", "a"},
                      {"É", "e"},
                      {"Í", "i"},
                      {"Ó", "o"},
                      {"Ú", "u"},
                      {"Ñ", "n"}}) {
    size_t i;
    while ((i = v.find(a)) != string::npos)
      v.replace(i, 2, b);
  }
  return v;
}
inline bool available(const Entity &e) {
  return e.state != "unavailable" && e.state != "unknown";
}
inline bool domain(const Entity &e, const string &d) {
  return e.id.starts_with(d + ".");
}
inline bool energy(const Entity &e) {
  return domain(e, "sensor") &&
         (e.unit == "W" || e.unit == "kW" || e.unit == "Wh" ||
          e.unit == "kWh" || e.kind == "energy" || e.kind == "power");
}
inline bool climate(const Entity &e) {
  return domain(e, "climate") || domain(e, "weather") ||
         (domain(e, "sensor") && (e.kind == "temperature" || e.unit == "°C" ||
                                  e.unit == "°F" || e.kind == "humidity"));
}
struct Dashboard {
  Tab tab = Summary;
  Items all;
  vector<string> fav;
  string filename, query, draft;
  bool inside = false, failed = false;
  int tile = 0, assign = -1;
  vector<string> slots = vector<string>(6);
  void save() {
    std::ofstream out(filename);
    out << J{{"favorites", fav}, {"slots", slots}}.dump(2);
    out.close();
    failed = !out;
  }
  string reading(int k) const {
    for (auto &e : all)
      if (e.id == slots[k])
        return available(e) ? (e.temp.empty() ? e.state + " " + e.unit : e.temp)
                            : "—";
    return slots[k].empty() ? "+" : "—";
  }
  void open(const string &url, const string &dir) {
    *this = Dashboard{};
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : url)
      hash = (hash ^ c) * 1099511628211ULL;
    filename = dir + "favorites-" + std::to_string(hash) + ".json";
    std::ifstream in(filename);
    if (!in)
      return;
    J j = J::parse(in, nullptr, false);
    if (j.is_object()) {
      if (j.contains("slots") && j["slots"].is_array())
        for (int k = 0; k < 6 && k < (int)j["slots"].size(); k++)
          if (j["slots"][k].is_string())
            slots[k] = j["slots"][k].get<string>();
      J list = j.value("favorites", J::array());
      j = std::move(list);
    }
    if (!j.is_array()) {
      failed = true;
      return;
    }
    for (auto &v : j)
      if (v.is_string() && !pinned(v.get<string>()))
        fav.push_back(v.get<string>());
  }
  bool pinned(const string &id) const {
    return std::find(fav.begin(), fav.end(), id) != fav.end();
  }
  void toggle(const string &id) {
    auto it = std::find(fav.begin(), fav.end(), id);
    if (it == fav.end())
      fav.push_back(id);
    else
      fav.erase(it);
    save();
  }
  Items select() const {
    Items out;
    if (tab == Summary)
      return out;
    if (tab == Favorites) {
      for (auto &id : fav) {
        auto it = std::find_if(all.begin(), all.end(),
                               [&](auto &e) { return e.id == id; });
        if (it != all.end())
          out.push_back(*it);
      }
      return out;
    }
    auto term = normalized(query);
    for (auto &e : all) {
      if (tab == Everything) {
        if (term.empty() ||
            normalized(e.name + " " + e.id).find(term) != string::npos)
          out.push_back(e);
        continue;
      }
      if (!available(e))
        continue;
      if ((tab == Controls && e.control()) || (tab == Energy && energy(e)) ||
          (tab == Climate && climate(e)))
        out.push_back(e);
    }
    if (tab != Everything)
      std::stable_sort(out.begin(), out.end(), [&](auto &a, auto &b) {
        auto rank = [&](auto &e) {
          if (pinned(e.id))
            return 0;
          if (domain(e, "light") || domain(e, "climate") || e.unit == "kW")
            return 1;
          return 2;
        };
        return rank(a) < rank(b);
      });
    return out;
  }
};
