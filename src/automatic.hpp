#pragma once
// No assumption about entity IDs, device brands, building layout or language.
struct Overview {
  struct Group {
    string title;
    int total = 0, known = 0, on = 0;
    void add(const Entity &e, bool isOn) {
      total++;
      if (available(e)) {
        known++;
        on += isOn;
      }
    }
    string count() const {
      if (!known)
        return "—";
      return std::to_string(on) + " / " + std::to_string(total) +
             (known < total ? " ?" : "");
    }
  };
  Group alerts{tr("Alertas", "Alerts")}, people{tr("En casa", "At home")},
      lights{tr("Luces", "Lights")}, hvac{tr("Clima", "Climate")},
      switches{tr("Interrupt.", "Switches")}, covers{tr("Aperturas", "Open")};
  vector<Group> groups;
  vector<string> ids;
  std::map<string, const Entity *> lookup;
  Overview(const Dashboard &d) : ids(d.slots) {
    vector<string> buckets[10];
    for (auto &e : d.all) {
      lookup[e.id] = &e;
      bool on = e.state == "on";
      bool contact =
          domain(e, "binary_sensor") &&
          (e.kind == "window" || e.kind == "door" || e.kind == "garage_door" ||
           e.kind == "opening" || e.kind == "smoke" || e.kind == "gas" ||
           e.kind == "moisture" || e.kind == "carbon_monoxide");
      if (contact)
        alerts.add(e, on);
      if (domain(e, "person"))
        people.add(e, e.state == "home");
      if (domain(e, "light"))
        lights.add(e, on);
      if (domain(e, "climate"))
        hvac.add(e, e.state != "off");
      if (domain(e, "switch"))
        switches.add(e, on);
      if (domain(e, "cover"))
        covers.add(e, e.state == "open");
      if (!available(e))
        continue;
      int rank = domain(e, "weather")   ? 0
                 : domain(e, "climate") ? 1
                 : domain(e, "light")   ? 2
                 : domain(e, "sensor") && (e.kind == "temperature" ||
                                           e.unit == "°C" || e.unit == "°F")
                     ? 3
                 : energy(e) && (e.unit == "W" || e.unit == "kW") ? 4
                 : domain(e, "cover")                             ? 5
                 : domain(e, "fan")                               ? 6
                 : domain(e, "sensor") && e.kind == "humidity"    ? 7
                 : domain(e, "media_player")                      ? 8
                 : energy(e)                                      ? 9
                                                                  : -1;
      if (rank >= 0)
        buckets[rank].push_back(e.id);
    }
    for (auto g : {alerts, people, lights, hvac, covers, switches})
      if (g.total)
        groups.push_back(g);
    auto add = [&](const string &id) {
      auto it = std::find(ids.begin(), ids.end(), "");
      if (it != ids.end() && lookup.count(id) &&
          std::find(ids.begin(), ids.end(), id) == ids.end())
        *it = id;
    };
    for (auto &id : d.fav)
      add(id);
    for (size_t n = 0; n < 6; n++)
      for (auto &b : buckets)
        if (n < b.size())
          add(b[n]);
  }
  string title(int i) const {
    auto it = lookup.find(ids[i]);
    if (it != lookup.end())
      return it->second->name;
    return ids[i].empty() ? tr("Asignar", "Assign") : ids[i];
  }
  string value(int i) const {
    auto it = lookup.find(ids[i]);
    if (it == lookup.end())
      return ids[i].empty() ? "+" : "—";
    auto &e = *it->second;
    if (!available(e))
      return "—";
    if (!e.temp.empty())
      return e.temp;
    if (e.state == "on")
      return tr("Encendido", "On");
    if (e.state == "off")
      return tr("Apagado", "Off");
    if (e.state == "open")
      return tr("Abierto", "Open");
    if (e.state == "closed")
      return tr("Cerrado", "Closed");
    return e.state + (e.unit.empty() ? "" : " " + e.unit);
  }
};
void schematic(const Overview &o) {
  if (!dash.inside) {
    house(o.lights.on);
    label(400,561,tr("Vista ilustrativa","Illustrative view"),17,230,muted);
    return;
  }
  SDL_Rect dest{368,94,408,306};
  if(interiorArt) SDL_RenderCopy(r,interiorArt,nullptr,&dest);
  else if(houseArt) SDL_RenderCopy(r,houseArt,nullptr,&dest);
  auto groups=dash.roomGroups();
  int page=std::clamp(dash.interiorPage,0,std::max(0,int((groups.size()+5)/6)-1));
  for(int j=0;j<6 && page*6+j<(int)groups.size();j++) {
    auto &g=groups[page*6+j]; int x=296+j%3*186,y=406+j/3*52;
    bool focus=dash.tile==9+page*6+j;
    rect(x,y,178,46,focus?mint:0x29465e,11);
    if(!focus) rect(x+2,y+2,174,42,0x142e49,9);
    label(x+11,y+20,g.name,16,155,focus?navy:white);
    label(x+11,y+37,g.state+(g.state=="1"?tr(" accesorio"," device"):tr(" accesorios"," devices")),13,155,focus?navy:muted);
  }
  if(groups.empty()) label(315,460,tr("No hay estancias con accesorios","No rooms with accessories"),20,530,muted);
  if(groups.size()>6) {
    rect(296,516,92,34,0x142e49,8);label(324,540,"<",22,50,mint);
    rect(762,516,92,34,0x142e49,8);label(790,540,">",22,50,mint);
    label(530,540,std::to_string(page+1)+" / "+std::to_string((groups.size()+5)/6),20,120,muted);
  }
  label(367,574,tr("Estancias de Home Assistant · Vista ilustrativa","Home Assistant rooms · Illustrative view"),16,500,muted);
}
