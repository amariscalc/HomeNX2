#pragma once
#include "api.hpp"
#include <cctype>
#include <sstream>
#include <map>
#include <unordered_map>
enum Tab {
  Summary,
  Rooms,
  Favorites,
  Settings,
  Controls,
  Climate,
  Everything,
  Energy,
  Cameras,
  Scenes,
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
inline bool accessory(const Entity &e) {
  auto d=e.domain();
  return d=="light" || d=="switch" || d=="climate" || d=="cover" || d=="fan" || d=="media_player" || d=="vacuum" || d=="scene" || d=="camera";
}
inline bool alertEntity(const Entity &e) {
  if(accessory(e) && e.state=="unavailable") return true;
  if(domain(e,"binary_sensor") && e.state=="on") {
    for(auto k:{"door","window","garage_door","opening","smoke","gas","moisture","carbon_monoxide","battery","problem","safety"}) if(e.kind==k) return true;
  }
  if(domain(e,"sensor") && e.kind=="battery" && e.unit=="%" && available(e)) {
    try { size_t n=0; double v=std::stod(e.state,&n); return n==e.state.size() && v>=0 && v<=15; } catch(...) {}
  }
  return false;
}
inline Items activeAlerts(const Items &all) { Items out; for(auto &e:all) if(alertEntity(e)) out.push_back(e); return out; }
// Shared data for selectable summary buttons.
inline Items summaryEntries(const Items &all,int kind) {
  if(kind==0) return activeAlerts(all);
  Items out;
  for(auto &e:all) if(domain(e,kind==1?"person":"light")) out.push_back(e);
  std::stable_sort(out.begin(),out.end(),[](auto &a,auto &b){return a.name<b.name;});
  return out;
}
struct Dashboard {
  Tab tab = Summary;
  Items all;
  vector<string> fav;
  string filename, query, draft, room;
  bool areasOk = false;
  bool dim = false;
  int refreshSeconds = 10;
  static string roomKey(const Entity &e) { return e.area.empty()?"Sin asignar / Unassigned":(e.floor.empty()?e.area:e.floor+" / "+e.area); }
  bool inside = false, failed = false;
  int tile = 0, assign = -1, interiorPage = 0;
  bool roomFromInterior = false;
  vector<string> slots = vector<string>(6);
  void save() {
    std::ofstream out(filename);
    out << J{{"favorites", fav}, {"slots", slots}, {"dim", dim}, {"refresh", refreshSeconds}}.dump(2);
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
      if (j.contains("dim") && j["dim"].is_boolean()) dim=j["dim"].get<bool>();
      if (j.contains("refresh") && j["refresh"].is_number_integer()) refreshSeconds=int(std::clamp(j["refresh"].get<long long>(),5LL,60LL));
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
  void moveFavorite(const string &id,int delta) {
    auto it=std::find(fav.begin(),fav.end(),id); if(it==fav.end())return;
    int i=int(it-fav.begin()),j=std::clamp(i+delta,0,int(fav.size())-1);
    if(i!=j){std::swap(fav[i],fav[j]);save();}
  }
  Items roomGroups() const {
    Items out;
        std::map<string,Entity> groups;
        for(auto &e:all) {
          if(!accessory(e)) continue;
          auto k=roomKey(e); auto &g=groups[k];
          g.id="room."+k; g.name=e.area.empty()?"Sin asignar / Unassigned":(e.floor.empty()?e.area:e.floor+" · "+e.area);
          g.state=std::to_string(g.attrs.value("count",0)+1); g.attrs["count"]=std::stoi(g.state); g.unit="";
        }
        for(auto &[k,g]:groups) out.push_back(g);
    return out;
  }
  Items select() const {
    Items out;
    if (tab == Settings || tab == Summary)
      return out;
    if (tab == Favorites) {
      for (auto &id : fav) {
        auto it = std::find_if(all.begin(), all.end(),
                               [&](auto &e) { return e.id == id; });
        if (it != all.end() && accessory(*it))
          out.push_back(*it);
      }
      return out;
    }
    if (tab == Rooms) {
      if (room.empty()) {
        out=roomGroups();
      } else {
        for(auto &e:all) if(accessory(e) && roomKey(e)==room) out.push_back(e);
        std::stable_sort(out.begin(),out.end(),[](auto &a,auto &b){return a.control()>b.control();});
      }
      return out;
    }
    if(tab==Energy || tab==Cameras || tab==Scenes) {
      for(auto &e:all) if((tab==Energy && energy(e))||(tab==Cameras && domain(e,"camera"))||(tab==Scenes && domain(e,"scene")))out.push_back(e);
      return out;
    }
    auto term = normalized(query);
    for (auto &e : all) {
      if (!accessory(e) && !(assign>=0 && (climate(e)||energy(e)))) continue;
      if (tab == Everything) {
        if (term.empty() ||
            normalized(e.name + " " + e.id).find(term) != string::npos)
          out.push_back(e);
        continue;
      }
      
      if ((tab == Controls && accessory(e)) || 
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
