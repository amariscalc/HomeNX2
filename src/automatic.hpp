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
  if (!dash.inside)
    house(o.lights.on);
  else {
    for (int i = 0; i < 6; i++) {
      int x = 455 + (i % 2) * 236, y = 178 + 117 * (i / 2) + (i % 2) * 43;
      int edge = dash.tile == i ? mint : 0x398ac1;
      auto tile = [&](int dy, int fill) {
        quad({x - 139, y + 12 + dy}, {x - 86, y - 75 + dy},
             {x + 139, y - 12 + dy}, {x + 86, y + 75 + dy}, fill, edge);
      };
      tile(10, 0x0b2548);
      tile(0, dash.tile == i ? 0x125566 : 0x113869);
      label(x - 77, y - 6, o.title(i), 16, 153, white);
      label(x - 68, y + 21, o.value(i), 19, 137, mint);
    }
  }
  label(400, 561, tr("Vista ilustrativa", "Illustrative view"), 17, 230, muted);
  if (o.lights.total) {
    label(616, 561, tr("Luces   ", "Lights   ") + o.lights.count(), 17, 205,
          o.lights.on ? amber : muted);
  }
}
