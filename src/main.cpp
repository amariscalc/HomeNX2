#ifdef __SWITCH__
#include <switch.h>
#define ROOT "romfs:/"
#define CFG "sdmc:/switch/HomeNX2/servidor.json"
#else
#define ROOT "romfs/"
#define CFG "servidor.json"
#endif
#include "api.hpp"
#include "dashboard.hpp"
#include "pair.hpp"
#include "profile.hpp"
#include "shutdown.hpp"
#include <SDL2/SDL.h>
Pairing pairer;
SDL_Renderer *display;
SDL_Surface *canvas;
SDL_Texture *frame;
const string pref =
    string(CFG).substr(0, string(CFG).find_last_of('/') + 1) + "language.txt";
const char *exitReason = "normal";
void exitLog(const char *line, bool first = false) {
#ifdef __SWITCH__
  const char *path = "sdmc:/switch/HomeNX2/exit.log";
#else
  if (!std::getenv("HOMENX2_TEST_LOG"))
    return;
  const char *path = "exit.log";
#endif
  if (auto f = std::fopen(path, first ? "w" : "a")) {
    std::fprintf(f, "%s\n", line);
    std::fclose(f);
  }
}
void changeLang() {
  english = !english;
  std::ofstream f(pref);
  f << (english ? "en" : "es");
  f.close();
}
string localError(string v) {
  if (!english)
    return v;
  static const std::pair<string, string> errors[] = {
      {"Respuesta inesperada", "Unexpected response"},
      {"Falta servidor.json. Consulta la guía.",
       "Missing servidor.json. See the guide."},
      {"Revisa la URL y el protocolo", "Check the server URL and protocol"},
      {"Revisa el token", "Check the token"},
      {"DNS .local (6) - Usa la IP LAN", "DNS .local (6) - Use the LAN IP"},
      {"Error de red", "Network error"},
      {"Memoria insuficiente", "Out of memory"},
      {"Certificado no válido", "Invalid certificate"},

      {"Token rechazado", "Token rejected"},
      {"Solo lectura", "Read only"},
      {"Error al procesar datos", "Data processing error"},
      {"No se pudo iniciar la tarea", "Could not start task"}};
  for (auto &[es, en] : errors)
    if (v == es)
      return en;
  return v;
}

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

SDL_Renderer *r;
SDL_Texture *art;
stbtt_fontinfo font;
constexpr int mint = 0x5ff6c5, white = 0xf6f8ff, navy = 0x03122c,
              panel = 0x172842;
void color(int c) {
  SDL_SetRenderDrawColor(r, c >> 16, (c >> 8) & 255, c & 255, 255);
}
void rect(int x, int y, int w, int h, int c, int radius = 0) {
  color(c);
  for (int i = 0; i < h; i++) {
    int d = std::max(0, radius - std::min(i, h - i - 1));
    int dx = radius - int(sqrt(radius * radius - d * d));
    SDL_Rect row{x + dx, y + i, w - 2 * dx, 1};
    SDL_RenderFillRect(r, &row);
  }
}
void img(SDL_Rect from, SDL_Rect to) { SDL_RenderCopy(r, art, &from, &to); }
void label(int x, int y, string s, int size, int limit, int c = white) {
  float scale = stbtt_ScaleForMappingEmToPixels(&font, size);
  const auto *p = (const unsigned char *)s.c_str();
  int end = x + limit;
  SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
  while (*p) {
    int cp = *p++;
    if (cp >= 192) {
      int n = cp < 224 ? 1 : cp < 240 ? 2 : 3;
      cp &= (1 << (6 - n)) - 1;
      while (n-- && *p)
        cp = cp * 64 + (*p++ & 63);
    }
    int adv, b;
    stbtt_GetCodepointHMetrics(&font, cp, &adv, &b);
    if (x + adv * scale > end)
      break;
    int w, h, dx, dy;
    auto bmp =
        stbtt_GetCodepointBitmap(&font, scale, scale, cp, &w, &h, &dx, &dy);
    for (int j = 0; j < h; j++)
      for (int i = 0; i < w; i++)
        if (auto alpha = bmp[j * w + i]) {
          SDL_SetRenderDrawColor(r, c >> 16, (c >> 8) & 255, c & 255, alpha);
          SDL_RenderDrawPoint(r, x + i + dx, y + j + dy);
        }
    stbtt_FreeBitmap(bmp, nullptr);
    x += int(adv * scale + .5);
  }
}
Items sample = {{"light.salon", "Luz del salón", "on", ""},
                {"sensor.temp", "Temperatura", "22", "°C"},
                {"sensor.solar", "Energía solar", "2,8", "kW"},
                {"fan.ventilador", "Ventilador", "off", ""},
                {"switch.enchufe", "Enchufe", "off", ""},
                {"sensor.bateria", "Batería", "76", "%"}};
enum Screen { Home, Pair, Review, Setup, Typing, Find, Demo, Live, Confirm };
Screen screen = Home;
int field = 0, letter = 0;
bool caps = false;
string addr = "https://", secret;
const string keys = "1234567890qwertyuiopasdfghjkl-zxcvbnm._~:/[]";
string keyname(int i) {
  if (i == 44)
    return tr("May", "Cap");
  if (i == 45)
    return "Del";
  if (i == 46)
    return "OK";
  if (i == 47)
    return tr("Fin", "End");
  return string(1, caps ? toupper(keys[i]) : keys[i]);
}
int pos = 0, menu = 0;
Items items;
Dashboard dash;
void showTab(Tab t, string id = "") {
  dash.tab = t;
  items = dash.select();
  pos = 0;
  for (int i = 0; i < (int)items.size(); i++)
    if (items[i].id == id)
      pos = i;
}
void findStart() {
  dash.draft = "";
  screen = Find;
  letter = 0;
  caps = false;
}

string message;
bool dirty = true, running = true;
struct Job {
  Items result;
  string error;
  Entity action;
  bool initial = false, probe = false;
  Api api;
};
Job job;
SDL_Thread *worker = nullptr;
SDL_atomic_t ready;
Uint32 last = 0;
int work(void *) {
  try {
    if (job.initial)
      job.api = Api::load(CFG, ROOT "cacert.pem");
    if (job.probe)
      job.api.ping();
    if (!job.action.id.empty()) {
      job.api.change(job.action);
      for (int i = 0; i < 35 && !shuttingDown.load(); ++i)
        SDL_Delay(10);
    }
    if (!shuttingDown.load())
      job.result = job.api.states();
  } catch (const std::runtime_error &e) {
    job.error = e.what();
  } catch (const std::bad_alloc &) {
    job.error = "RAM";
  } catch (...) {
    job.error = "Error al procesar datos";
  }
  SDL_AtomicSet(&ready, 1);
  return 0;
}
void start(bool initial = false, Entity action = {}) {
  if (worker)
    return;
  job.initial = initial;
  job.probe = screen == Setup;
  job.action = action;
  job.error.clear();
  message.clear();
  SDL_AtomicSet(&ready, 0);
  worker = SDL_CreateThread(work, "home", nullptr);
  if (!worker)
    message = "No se pudo iniciar la tarea";
  dirty = true;
}
void poll() {
  if (screen == Pair) {
    try {
      pairer.tick();
      if (pairer.pending && pairer.peer.fd < 0) {
        job.api = std::move(*pairer.pending);
        pairer.stop();
        screen = Review;
        dirty = true;
      }
    } catch (const std::exception &e) {
      message = e.what();
      pairer.stop();
      screen = Setup;
      dirty = true;
    }
  }
  if (worker && SDL_AtomicGet(&ready)) {
    SDL_WaitThread(worker, nullptr);
    worker = nullptr;
    dirty = true;
    last = SDL_GetTicks();
    message = job.error;
    if (message.empty()) {
      string id = items.empty() ? "" : items[pos].id;
      if (screen != Live)
        holo.load(pref.substr(0, pref.find_last_of('/') + 1) +
                  "HomeNX2-CasaHolo.json");
      if (screen != Live)
        dash.open(job.api.url, pref.substr(0, pref.find_last_of('/') + 1));
      dash.all = std::move(job.result);
      holo.match(dash.all);
      screen = Live;
      showTab(dash.tab, id);
    }
  }
  if (screen == Live && !worker && message.empty() &&
      SDL_GetTicks() - last > 10000)
    start();
}
int picture(const Entity &e) {
  if (e.id.starts_with("light."))
    return 0;
  if (e.unit == "°C" || e.unit == "°F")
    return 1;
  if (e.unit == "kW" || e.unit == "W")
    return 2;
  if (e.id.starts_with("fan."))
    return 3;
  if (e.id.starts_with("switch."))
    return 4;
  if (e.id.find("batter") != string::npos || e.id.find("bater") != string::npos)
    return 5;
  return -1;
}
#include "summary.hpp"
void draw() {
  color(navy);
  SDL_RenderClear(r);
  if (screen == Home) {
    img({0, 0, 1199, 650}, {0, 0, 1200, 675});
    rect(0, 125, 480, 460, navy);
    label(49, 219, tr("Conecta", "Connect"), 77, 420);
    label(49, 302, tr("tu casa", "your home"), 74, 430);
    for (int i = 0; i < 2; ++i) {
      rect(52, 376 + 107 * i, 417, 89, menu == i ? mint : panel, 17);
      label(86, 432 + 107 * i,
            i ? tr("Probar demo", "Try Demo")
              : tr("Configurar servidor", "Configure Server"),
            31, 370, menu == i ? navy : white);
    }
    rect(50, 597, 379, 57, panel, 18);
    rect(444, 605, 371, 45, navy, 14);
    label(462, 634, "Alberto Antonio Mariscal Casado", 20, 350, 0xc0cee3);
    label(
        75, 634,
        tr("X    Idioma     ‹  Español  ›", "X    Language     ‹  English  ›"),
        22, 348, mint);
    if (english) {
      rect(820, 591, 380, 84, navy);
      label(875, 639, "A   Select        B   Back", 24, 320);
    }
  } else if (screen == Pair) {
    label(54, 85, tr("Configurar con el móvil", "Set up by phone"), 44, 1070);
    auto &q = *pairer.qr;
    int n = q.getSize(), m = 420 / (n + 8), side = (n + 8) * m;
    rect(55, 146, side, side, 0xffffff);
    for (int y = 0; y < n; y++)
      for (int x = 0; x < n; x++)
        if (q.getModule(x, y))
          rect(55 + (4 + x) * m, 146 + (4 + y) * m, m, m, 0);
    label(509, 183,
          tr("1   Escanea en la misma Wi-Fi.", "1   Scan on the same Wi-Fi."),
          29, 671);
    label(509, 242,
          tr("2   Verifica la huella del certificado.",
             "2   Check the certificate fingerprint."),
          27, 671);
    label(509, 289,
          tr("Si no puedes verificarla, cancela.",
             "If you cannot verify it, cancel."),
          24, 669, 0xffcb96);
    label(509, 346, "SHA-256", 20, 590, mint);
    for (int j = 0; j < 2; j++)
      label(509, 381 + j * 32, pairer.fingerprint.substr(j * 32, 32), 23, 680);
    label(509, 484,
          tr("3   Introduce URL y token en el móvil.",
             "3   Enter URL and token on your phone."),
          26, 670);
    label(509, 546,
          tr("Un solo uso   /   Caduca en 3 minutos",
             "One use   /   Expires in 3 minutes"),
          22, 650, mint);
    label(950, 638, tr("B   Cancelar", "B   Cancel"), 24, 230);
  } else if (screen == Review) {
    label(65, 150, tr("¿Conectar a este servidor?", "Connect to this server?"),
          44, 1100);
    for (int i = 0; i < 6; i++)
      if (i * 44 < (int)job.api.url.size())
        label(65, 230 + i * 38, job.api.url.substr(i * 44, 44), 24, 1100, mint);
    if (job.api.url.starts_with("http://"))
      label(65, 477,
            tr("HTTP local: el token se enviará sin cifrar. Usa solo una red "
               "de confianza.",
               "Local HTTP sends your token in plain text. Use only a trusted "
               "network."),
            24, 1100, 0xffbb95);
    label(65, 540, tr("Solo para esta sesión", "For this session only"), 26,
          990);
    label(65, 638, tr("A    Conectar", "A    Connect"), 26, 450, mint);
    label(950, 638, tr("B    Cancelar", "B    Cancel"), 26, 230);
  } else if (screen == Setup) {
    img({0, 0, 1199, 650}, {0, 0, 1200, 675});
    rect(22, 118, 552, 509, navy, 24);
    label(449, 156, "0.4.0", 18, 110, mint);
    label(52, 203, tr("Configurar servidor", "Configure Server"), 43, 515);
    string choices[] = {
        addr,
        string(std::min<size_t>(secret.size(), 16), '*') +
            (secret.empty() ? tr("Token de acceso", "Access token")
                            : "   (" + std::to_string(secret.size()) + ")"),
        worker ? tr("Conectando…", "Connecting…")
               : tr("Conectar una vez", "Connect once"),
        tr("Cargar servidor.json", "Load servidor.json")};
    for (int i = 0; i < 4; i++) {
      rect(52, 230 + i * 71, 505, 60, field == i ? mint : panel, 14);
      label(73, 269 + i * 71, choices[i], 23, 464, field == i ? navy : white);
    }
    rect(52, 514, 505, 60, field == 4 ? mint : panel, 14);
    label(73, 553, tr("Configurar con QR", "Set up with QR"), 23, 459,
          field == 4 ? navy : white);
    if (english) {
      rect(820, 591, 380, 84, navy);
      label(875, 639, "A   Select        B   Back", 24, 320);
    }
    label(52, 608,
          message.empty() ? tr("La entrada manual se borra al salir.",
                               "Manual entries expire on exit.")
                          : localError(message),
          19, 518, message.empty() ? white : 0xffbb95);
  } else if (screen == Typing || screen == Find) {
    if (screen == Find) {
      label(65, 90, tr("Buscar por nombre o ID", "Search name or ID"), 36,
            1090);
      label(65, 155, dash.draft + "_", 28, 1080, mint);
    } else {
      label(65, 90,
            field ? tr("Token de acceso", "Access token")
                  : tr("URL del servidor", "Server URL"),
            42, 1050);
      label(65, 160,
            field ? string(std::min<size_t>(secret.size(), 22), '*') + "   " +
                        std::to_string(secret.size())
                  : addr.substr(addr.size() > 54 ? addr.size() - 54 : 0),
            26, 1080, mint);
    }
    for (int i = 0; i < 48; i++) {
      int x = 60 + i % 12 * 90, y = 212 + i / 12 * 86;
      rect(x, y, 81, 75, letter == i ? mint : panel, 14);
      label(x + 18, y + 47, keyname(i), 23, 60, letter == i ? navy : white);
    }
    label(68, 630,
          tr("A   Escribir      X   Borrar      May   Mayúsculas      OK   "
             "Siguiente      Fin   Volver",
             "A   Type       X   Delete       Shift   Uppercase       OK   "
             "Next       End   Return"),
          23, 1090);
  } else {
    if (screen == Demo) {
      img({0, 660, 1199, 156}, {0, 0, 1200, 161});
      if (english) {
        rect(0, 84, 480, 76, navy);
        label(53, 141, "My Home", 53, 430);
      }
    } else
      nav();
    if (screen == Live && dash.tab == Summary)
      summary();
    else {
      if (screen != Demo) {
        label(36, 136,
              dash.assign >= 0 ? tr("Indicador ", "Metric ") +
                                     std::to_string(dash.assign + 1)
                               : titleFor(dash.tab),
              34, 412);
        if (dash.tab == Everything)
          label(451, 132,
                dash.query.empty() ? tr("Buscar", "Search") : dash.query, 22,
                360, mint);
      }
      int base = pos / 6 * 6;
      if (items.size() > 6)
        label(930, 135,
              "<    " + std::to_string(pos / 6 + 1) + " / " +
                  std::to_string((items.size() + 5) / 6) + "    >",
              25, 220);
      if (items.empty())
        label(40, 300,
              dash.tab == Favorites
                  ? tr("Pulsa Y sobre una tarjeta para guardarla aquí",
                       "Press Y on a card to save it here")
                  : tr("Sin resultados", "No matches"),
              30, 920);
      SDL_Rect pics[] = {{39, 837, 172, 164},   {435, 835, 147, 166},
                         {801, 838, 164, 162},  {37, 1035, 172, 170},
                         {436, 1037, 155, 167}, {803, 1038, 160, 169}};
      for (int i = 0; i < 6 && base + i < (int)items.size(); i++) {
        auto &e = items[base + i];
        int x = 29 + i % 3 * 387, y = 173 + i / 3 * 205;
        rect(x, y, 370, 189, pos == base + i ? mint : 0x415572, 23);
        int gap = pos == base + i ? 4 : 1;
        rect(x + gap, y + gap, 370 - 2 * gap, 189 - 2 * gap, panel, 22 - gap);
        if (screen != Demo && dash.pinned(e.id))
          rect(x + 330, y + 14, 21, 21, mint, 10);
        int pic = picture(e);
        if (pic >= 0)
          img(pics[pic], {x + 10, y + 11, 160, 167});
        else {
          rect(x + 26, y + 43, 98, 98, 0x243b59, 34);
          label(x + 40, y + 110,
                domain(e, "climate")         ? "AC"
                : domain(e, "binary_sensor") ? "01"
                                             : "HA",
                34, 78, mint);
        }
        int tx = x + (pic >= 0 ? 182 : 140), width = x + 356 - tx;
        label(tx, y + 72, e.name, e.name.size() > 13 ? 20 : 24, width);
        if (e.control()) {
          bool on = e.state == "on";
          rect(tx + 5, y + 99, 78, 42, on ? mint : 0x50617d, 21);
          rect(tx + (on ? 45 : 9), y + 103, 34, 34, white, 17);
        } else
          label(tx, y + 134,
                e.temp.empty() ? e.state + " " + e.unit
                               : e.temp + " " + e.state,
                e.state.size() + e.unit.size() > 7 ? 23 : 37, width);
      }
    }
    if (screen == Demo) {
      label(34, 640, tr("Modo demo", "Demo mode"), 22, 480, mint);
      label(855, 640, tr("A  Seleccionar    B  Volver", "A  Select    B  Back"),
            24, 330);
    } else {
      string hint =
          message.empty()
              ? (dash.failed
                     ? tr("No se pudo guardar en SD", "Could not save to SD")
                 : worker ? tr("Actualizando…", "Refreshing…")
                 : dash.tab == Summary
                     ? tr("A  Asignar indicador     ZL  Automático     Y  "
                          "Interior / Exterior",
                          "A  Assign metric     ZL  Automatic     Y  Interior "
                          "/ Exterior")
                 : items.empty() ? ""
                                 : items[pos].name + "   /   " + items[pos].id)
              : localError(message);
      label(35, 615, hint, 18, 1120, message.empty() ? muted : amber);
      label(35, 654, tr("L / R   Vistas", "L / R   Tabs"), 19, 180, cyan);
      label(218, 654, tr("X   Actualizar", "X   Refresh"), 19, 164);
      label(416, 654, tr("–   Buscar", "–   Search"), 19, 162, mint);
      label(592, 654,
            dash.tab == Summary ? tr("Y   Vista", "Y   View")
                                : tr("Y   Favorito", "Y   Favorite"),
            19, 175);
      label(798, 654,
            dash.assign >= 0 ? tr("A   Asignar", "A   Assign")
                             : tr("A   Elegir", "A   Select"),
            19, 164);
      label(1018, 654, tr("B   Volver", "B   Back"), 19, 162);
    }
    if (screen == Confirm) {
      rect(238, 198, 724, 280, mint, 26);
      rect(241, 201, 718, 274, navy, 24);
      auto &e = items[pos];
      label(282, 269,
            e.state == "on" ? tr("¿Apagar?", "Turn off?")
                            : tr("¿Encender?", "Turn on?"),
            38, 630);
      label(282, 322, e.name, 29, 640);
      label(282, 359, e.id, 20, 640);
      label(282, 430,
            tr("A    Confirmar                 B    Cancelar",
               "A    Confirm                 B    Cancel"),
            26, 650, mint);
    }
  }
  SDL_RenderPresent(r);
  SDL_UpdateTexture(frame, nullptr, canvas->pixels, canvas->pitch);
  SDL_RenderClear(display);
  SDL_RenderCopy(display, frame, nullptr, nullptr);
  SDL_RenderPresent(display);
}
enum Key {
  Left,
  Right,
  Up,
  Down,
  Accept,
  Back,
  Refresh,
  Exit,
  PrevTab,
  NextTab,
  Pin,
  Search,
  PrevPage,
  NextPage
};
void key(Key k) {
  if (k == Exit) {
    exitReason = "plus";
    shuttingDown = true;
    running = false;
    return;
  }
  if (worker)
    return;
  dirty = true;
  if (k == Back && screen == Find) {
    screen = Live;
    if (dash.assign >= 0) {
      dash.assign = -1;
      showTab(Summary);
    }
    return;
  }
  if (k == Back && screen == Live && dash.tab != Summary) {
    dash.assign = -1;
    dash.query.clear();
    showTab(Summary);
    return;
  }
  if (k == Back) {
    if (screen == Pair || screen == Review) {
      pairer.stop();
      job = Job{};
      screen = Setup;
    } else if (screen == Typing)
      screen = Setup;
    else if (screen == Confirm)
      screen = Live;
    else if (screen == Home) {
      exitReason = "back";
      shuttingDown = true;
      running = false;
    } else {
      screen = Home;
      items.clear();
      dash = Dashboard{};
      job = Job{};
      secret.clear();
      field = 0;
      message.clear();
      pos = 0;
    }
    return;
  }
  if (screen == Pair)
    return;
  if (screen == Review) {
    if (k == Accept) {
      addr = job.api.url;
      secret = job.api.token;
      field = 2;
      screen = Setup;
      start();
    }
    return;
  }
  if (screen == Home) {
    if (k == Refresh || k == Left || k == Right)
      changeLang();
    if (k == Up || k == Down)
      menu ^= 1;
    if (k == Accept) {
      if (menu) {
        screen = Demo;
        items = sample;
        if (english) {
          const char *names[] = {"Living Room", "Room Temp",  "Solar Power",
                                 "Fan",         "Smart Plug", "Battery"};
          for (int i = 0; i < 6; i++)
            items[i].name = names[i];
          items[2].state = "2.8";
        }
      } else
        screen = Setup;
    }
  } else if (screen == Setup) {
    if (k == Up || k == Down)
      field = (field + (k == Down ? 1 : 4)) % 5;
    if (k == Accept) {
      if (field < 2) {
        screen = Typing;
        letter = 0;
        caps = false;
      } else if (field == 4) {
        try {
          message.clear();
          pairer.begin(lanAddress());
          screen = Pair;
        } catch (const std::exception &e) {
          pairer.stop();
          message = e.what();
        }
      } else if (field == 3)
        start(true);
      else
        try {
          job.api = Api::from(
              J{{"url", addr}, {"token", secret}, {"permitir_http", true}},
              ROOT "cacert.pem");
          if (addr.starts_with("http://"))
            screen = Review;
          else
            start();
        } catch (const std::exception &e) {
          message = e.what();
        }
    }
  } else if (screen == Typing || screen == Find) {
    auto &v = screen == Find ? dash.draft : field ? secret : addr;
    letter = (letter + 48 +
              (k == Left    ? -1
               : k == Right ? 1
               : k == Down  ? 12
               : k == Up    ? -12
                            : 0)) %
             48;
    if (k == Refresh || (k == Accept && letter == 45)) {
      if (!v.empty())
        v.pop_back();
    } else if (k == Accept) {
      if (letter == 44)
        caps = !caps;
      else if (letter >= 46 && screen == Find) {
        screen = Live;
        if (letter == 46) {
          dash.query = dash.draft;
          showTab(Everything);
        } else if (dash.assign >= 0) {
          dash.assign = -1;
          showTab(Summary);
        }
      } else if (letter >= 46) {
        if (letter == 46)
          field++;
        screen = Setup;
      } else if (v.size() < (screen == Find ? 48 : field ? 4096 : 255))
        v += keyname(letter);
    }
  } else if (screen == Confirm) {
    if (k == Accept) {
      screen = Live;
      start(false, items[pos]);
    }
  } else {
    if (screen == Live) {
      if (k == Refresh) {
        start();
        return;
      }
      if (k == Search) {
        findStart();
        return;
      }
      if (k == NextTab || k == PrevTab) {
        dash.query.clear();
        showTab(Tab((dash.tab + (k == NextTab ? 1 : TabCount - 1)) % TabCount));
        if (dash.tab == Summary)
          dash.assign = -1;
        return;
      }
      if (dash.tab == Summary) {
        if (k == PrevPage) {
          dash.slots[dash.tile].clear();
          dash.save();
        }
        if (k == Pin)
          dash.inside = !dash.inside;
        if (k == Left || k == Right || k == Up || k == Down)
          dash.tile = (dash.tile + ((k == Right || k == Down) ? 1 : 5)) % 6;
        if (k == Accept) {
          dash.assign = dash.tile;
          findStart();
        }
        return;
      }
      if ((k == NextPage || k == PrevPage) && !items.empty()) {
        pos = std::clamp(pos / 6 + (k == NextPage ? 1 : -1), 0,
                         int(items.size() - 1) / 6) *
              6;
        return;
      }
      if (k == Pin && !items.empty()) {
        string id = items[pos].id;
        dash.toggle(id);
        showTab(dash.tab, id);
        return;
      }
      if (k == Accept && dash.assign >= 0 && !items.empty()) {
        dash.slots[dash.assign] = items[pos].id;
        dash.assign = -1;
        dash.save();
        dash.query.clear();
        showTab(Summary);
        return;
      }
    }
    if (items.empty())
      return;
    int delta = k == Left    ? -1
                : k == Right ? 1
                : k == Up    ? -3
                : k == Down  ? 3
                             : 0;
    pos = std::clamp(pos + delta, 0, int(items.size()) - 1);
    auto &e = items[pos];
    if (k == Accept && e.control()) {
      if (screen == Demo)
        e.state = e.state == "on" ? "off" : "on";
      else if (message.empty())
        screen = Confirm;
    }
  }
}
void tap(int x, int y) {
  if (worker)
    return;
  if (screen == Live) {
    if (y >= 14 && y < 72 && x >= 275 && x < 1169) {
      Tab t = Tab((x - 275) / 149);
      dash.query.clear();
      if (t == Summary)
        dash.assign = -1;
      showTab(t);
      dirty = true;
      return;
    }
    if (y > 621) {
      if (x < 200)
        key(NextTab);
      else if (x < 390)
        key(Refresh);
      else if (x < 575)
        key(Search);
      else if (x < 780)
        key(Pin);
      else if (x < 995)
        key(Accept);
      else
        key(Back);
      return;
    }
    if (dash.tab == Summary) {
      if (x >= 875 && x < 1171 && y >= 88 && y < 586) {
        dash.tile = (y - 88) / 83;
        key(Accept);
      } else if (y >= 80 && y < 590 && (x >= 285 || y > 490))
        key(Pin);
      return;
    }
    if (dash.tab == Everything && x >= 432 && x < 830 && y >= 85 && y <= 157) {
      key(Search);
      return;
    }
  }
  if (screen == Confirm) {
    if (y > 380 && y < 463 && x > 258 && x < 930)
      key(x < 575 ? Accept : Back);
    return;
  }
  if ((screen == Pair || screen == Review) && y > 586) {
    if (x > 900)
      key(Back);
    else if (screen == Review && x < 500)
      key(Accept);
    return;
  }
  if (screen == Home && y > 590 && x > 45 && x < 436) {
    key(Refresh);
    return;
  }
  if (y > 595 && x > 1040) {
    key(Back);
    return;
  }
  if (screen == Home && x >= 50 && x < 474 &&
      ((y >= 375 && y < 465) || (y >= 482 && y < 572))) {
    menu = y >= 482;
    key(Accept);
  } else if (screen == Setup && x > 50 && x < 557 && y >= 230 && y < 574) {
    field = (y - 230) / 71;
    key(Accept);
  } else if ((screen == Typing || screen == Find) && x >= 60 && x < 1140 &&
             y >= 212 && y < 556) {
    letter = (y - 212) / 86 * 12 + (x - 60) / 90;
    key(Accept);
  } else if (screen == Live || screen == Demo) {
    if (y >= 90 && y < 155 && x >= 910 && items.size() > 6) {
      int page = pos / 6 + (x < 1010 ? -1 : 1);
      if (page >= 0 && page * 6 < (int)items.size()) {
        pos = page * 6;
        dirty = true;
      }
      return;
    }
    if (y > 598 && x < 230) {
      key(Refresh);
      return;
    }
    if (x < 29 || y < 173 || y >= 583 || x >= 1190 || (x - 29) % 387 >= 370 ||
        (y - 173) % 205 >= 189)
      return;
    int i = pos / 6 * 6 + (x - 29) / 387 + 3 * ((y - 173) / 205);
    if (i < (int)items.size()) {
      pos = i;
      key(Accept);
    }
  }
}
int main(int argc, char **argv) {
#ifdef __SWITCH__
  if (R_FAILED(romfsInit()))
    return 1;
  bool sockets = R_SUCCEEDED(socketInitializeDefault());
  padConfigureInput(1, HidNpadStyleSet_NpadStandard);
  PadState pad;
  padInitializeDefault(&pad);
  hidInitializeTouchScreen();
  bool touched = false;
#endif
  if (curl_global_init(CURL_GLOBAL_DEFAULT) || SDL_Init(SDL_INIT_VIDEO))
    return 2;
  auto win = SDL_CreateWindow("HomeNX2", SDL_WINDOWPOS_CENTERED,
                              SDL_WINDOWPOS_CENTERED,
#ifdef __SWITCH__
                              1280, 720,
#else
                              1280, 720,
#endif
                              0);
  if (!win)
    return 3;
  string lang;
  std::ifstream(pref) >> lang;
  english = lang == "en";
#ifndef __SWITCH__
  signal(SIGPIPE, SIG_IGN);
#endif
  // Draw at 1:1, then scale a single completed texture to avoid gaps between
  // scanlines.
  display = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
  canvas = SDL_CreateRGBSurfaceWithFormat(0, 1200, 675, 32,
                                          SDL_PIXELFORMAT_ARGB8888);
  if (!display || !canvas)
    return 4;
  frame = SDL_CreateTexture(display, SDL_PIXELFORMAT_ARGB8888,
                            SDL_TEXTUREACCESS_STREAMING, 1200, 675);
  if (!frame)
    return 4;
  r = SDL_CreateSoftwareRenderer(canvas);
  if (!r)
    return 4;
  SDL_RenderSetLogicalSize(display, 1200, 675);
  int w, h, n;
  auto px = stbi_load(ROOT "design.png", &w, &h, &n, 4);
  if (!px)
    return 5;
  art = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC,
                          w, h);
  if (!art || SDL_UpdateTexture(art, nullptr, px, w * 4))
    return 6;
  stbi_image_free(px);
  std::ifstream in(ROOT "Outfit.ttf", std::ios::binary);
  vector<unsigned char> data((std::istreambuf_iterator<char>(in)), {});
  if (data.empty() || !stbtt_InitFont(&font, data.data(), 0))
    return 7;
#ifndef __SWITCH__
  if (argc == 2 && string(argv[1]) == "--language-test") {
    key(Refresh);
    draw();
    SDL_SaveBMP(canvas, "language.bmp");
    running = false;
  }
  if (argc == 2 && string(argv[1]) == "--check-english") {
    if (!english)
      return 33;
    key(Accept);
    draw();
    SDL_SaveBMP(canvas, "english.bmp");
    running = false;
  }
  if (argc == 2 && string(argv[1]) == "--pair-test") {
    pairer.begin(htonl(INADDR_LOOPBACK));
    screen = Pair;
    if (screen != Pair)
      return 21;
    draw();
    SDL_SaveBMP(canvas, "test-qr.bmp");
    while (screen == Pair) {
      poll();
      SDL_Delay(8);
    }
    if (screen != Review || job.api.token != "fixture")
      return 22;
    key(Back);
    if (screen != Setup || !job.api.token.empty())
      return 23;
    running = false;
  }
  if (argc == 2 && string(argv[1]) == "--holo") {
    holo.load("HomeNX2-CasaHolo.json");
    if (holo.metrics.size() != 6)
      return 81;
    screen = Live;
    dash.open("demo", "");
    holo.match(dash.all);
    if (holo.active)
      return 82;
    auto put = [](string id, string state, string unit = "", string temp = "") {
      if (!id.empty())
        dash.all.push_back({id, "Demo", state, unit, "", temp});
    };
    for (int i = 0; i < 10; i++)
      put(holo.panels[i], std::to_string(98 + 4 * i), "W");
    string values[] = {"1.16", "36", "0.70", "-0.46", "53", "sunny"};
    for (int i = 0; i < 6; i++)
      put(holo.metrics[i], values[i], i == 1 || i == 4 ? "%" : "kW",
          i == 5 ? "8.7°" : "");
    for (auto &id : holo.people)
      put(id, "home");
    int n = 0, d = 0;
    for (auto &z : holo.rooms) {
      if (!z.ac.empty()) {
        ++n;
        put(z.ac, n == 1 ? "cool" : "off", "",
            std::to_string(18 + n % 3) + "°");
      }
      put(z.light, "on");
      for (auto &id : z.sensors)
        put(id, ++d == 2 ? "on" : "off");
    }
    holo.match(dash.all);
    if (!holo.active)
      return 83;
    showTab(Summary);
    draw();
    SDL_SaveBMP(canvas, "outside.bmp");
    key(Pin);
    draw();
    SDL_SaveBMP(canvas, "inside.bmp");
    running = false;
  }
  if (argc == 2 && string(argv[1]) == "--auto") {
    screen = Live;
    dash.open("auto-test", "");
    dash.all = {{"light.dining", "Comedor", "on", ""},
                {"weather.local", "Exterior", "cloudy", "", "", "15°"},
                {"climate.upstairs", "Dormitorio", "heat", "", "", "21°"},
                {"cover.blind", "Persiana del salón", "closed", ""},
                {"sensor.hum", "Humedad", "48", "%", "humidity"},
                {"sensor.kitchen", "Cocina", "19", "°C", "temperature"},
                {"person.a", "A", "home", ""},
                {"binary_sensor.b", "B", "off", "", "window"}};
    holo.load("HomeNX2-CasaHolo.json");
    holo.match(dash.all);
    if (holo.active)
      return 90;
    showTab(Summary);
    draw();
    SDL_SaveBMP(canvas, "auto.bmp");
    key(Pin);
    draw();
    SDL_SaveBMP(canvas, "auto-inside.bmp");
    if (Overview(dash).ids[0] != "weather.local")
      return 91;
    dash.toggle("cover.blind");
    if (Overview(dash).ids[0] != "cover.blind")
      return 92;
    dash.slots[0] = "person.a";
    dash.save();
    dash.open("second-test", "");
    dash.all = {{"light.b", "B", "off", ""}};
    if (Overview(dash).ids[0] != "light.b" || !dash.fav.empty())
      return 93;
    dash.open("auto-test", "");
    if (dash.slots[0] != "person.a")
      return 94;
    key(PrevPage);
    if (!dash.slots[0].empty())
      return 95;
    running = false;
  }
  if (argc == 2 && string(argv[1]) == "--dashboard") {
    screen = Live;
    dash.open("demo", "");
    for (int i = 0; i < 806; i++)
      dash.all.push_back(
          {"binary_sensor.example" + std::to_string(i), "Door", "off", ""});
    dash.all.insert(dash.all.end(), sample.begin(), sample.end());
    dash.all.push_back({"person.demo", "Demo", "home", ""});
    dash.all.push_back({"climate.demo", "Salón", "cool", "", "", "22"});
    dash.all.push_back({"sensor.casa", "Casa", "2,1", "kW"});
    dash.all.push_back({"sensor.red", "Red", "0,7", "kW"});
    dash.all.push_back({"sensor.ev", "EV", "53", "%"});
    dash.all.push_back({"binary_sensor.door", "Puerta", "off", "", "door"});
    dash.slots = {"sensor.solar", "sensor.bateria", "sensor.casa",
                  "sensor.red",   "sensor.ev",      "sensor.temp"};
    showTab(Summary);
    draw();
    SDL_SaveBMP(canvas, "summary.bmp");
    key(Pin);
    draw();
    SDL_SaveBMP(canvas, "inside.bmp");
    key(PrevTab);
    if (items.size() != 818 || (items.size() + 5) / 6 != 137)
      return 41;
    key(Search);
    dash.draft = "salon";
    letter = 46;
    key(Accept);
    if (items.size() != 2)
      return 42;
    key(Pin);
    key(Back);
    key(NextTab);
    if (items.size() != 1)
      return 43;
    key(NextTab);
    if (items.size() != 3)
      return 46;
    key(NextTab);
    if (items.size() != 3)
      return 47;
    key(NextTab);
    if (items.size() != 2)
      return 48;
    key(Back);
    key(Accept);
    dash.draft = "solar";
    letter = 46;
    key(Accept);
    key(Accept);
    if (dash.tab != Summary || dash.reading(0) != "2,8 kW")
      return 44;
    dash.open("demo", "");
    if (dash.fav.size() != 1 || dash.slots[0] != "sensor.solar")
      return 45;
    running = false;
  }
  if (argc == 3 && string(argv[1]) == "--fixture") {
    addr = argv[2];
    secret = "fixture";
    screen = Setup;
    field = 2;
    key(Accept);
    auto drain = []() {
      while (worker) {
        poll();
        SDL_Delay(10);
      }
    };
    drain();
    key(PrevTab);
    if (screen != Live || items.size() != 2)
      return 14;
    key(Accept);
    if (screen != Confirm)
      return 15;
    key(Back);
    if (screen != Live || worker)
      return 16;
    key(Accept);
    key(Accept);
    drain();
    if (!message.empty() || items[0].state != "on")
      return 17;
    running = false;
  }
  if (argc > 1 && string(argv[1]) == "--test") {
    key(Down);
    key(Accept);
    draw();
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, 1200, 675, 32,
                                                    SDL_PIXELFORMAT_ARGB8888);
    if (SDL_RenderReadPixels(r, nullptr, s->format->format, s->pixels,
                             s->pitch) ||
        SDL_SaveBMP(s, "demo.bmp"))
      return 8;
    SDL_FreeSurface(s);
    tap(90, 210);
    if (items[0].state != "off")
      return 9;
    key(Down);
    key(Accept);
    if (items[3].state != "on")
      return 10;
    key(Back);
    key(Up);
    key(Accept);
    if (screen != Setup)
      return 11;
    field = 4;
    draw();
    SDL_SaveBMP(canvas, "setup.bmp");
    SDL_Surface *out = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32,
                                                      SDL_PIXELFORMAT_ARGB8888);
    if (!out ||
        SDL_RenderReadPixels(display, nullptr, out->format->format, out->pixels,
                             out->pitch) ||
        SDL_SaveBMP(out, "output.bmp"))
      return 29;
    SDL_FreeSurface(out);
    field = 0;
    key(Accept);
    draw();
    tap(65, 220);
    if (addr != "https://1")
      return 12;
    key(Refresh);
    key(Back);
    if (addr != "https://" || screen != Setup)
      return 13;
    key(Back);
    bool was = english;
    key(Refresh);
    draw();
    if (english == was)
      return 18;
    key(Refresh);
    running = false;
  }
#endif
#ifndef __SWITCH__
  if (argc > 1 && string(argv[1]) == "--exit-test") {
    if (argc > 2 && string(argv[2]) == "pair") {
      pairer.begin(htonl(INADDR_LOOPBACK));
      screen = Pair;
    }
    if (argc > 2 && string(argv[2]) == "demo") {
      key(Down);
      key(Accept);
    }
    if (argc > 2 && string(argv[2]) == "back")
      key(Back);
    else
      key(Exit);
  }
  if (argc == 3 && string(argv[1]) == "--exit-transfer") {
    addr = argv[2];
    secret = "fixture";
    screen = Setup;
    field = 2;
    key(Accept);
    if (!worker)
      return 34;
    SDL_Delay(250);
    key(Exit);
  }
#endif
  while (running) {
#ifdef __SWITCH__
    if (!appletMainLoop()) {
      exitReason = "applet";
      break;
    }
    padUpdate(&pad);
    auto b = padGetButtonsDown(&pad);
    if (b & HidNpadButton_Plus) {
      key(Exit);
      break;
    } else if (b & HidNpadButton_L)
      key(PrevTab);
    else if (b & HidNpadButton_R)
      key(NextTab);
    else if (b & HidNpadButton_ZL)
      key(PrevPage);
    else if (b & HidNpadButton_ZR)
      key(NextPage);
    else if (b & HidNpadButton_Minus)
      key(Search);
    else if (b & HidNpadButton_Y)
      key(Pin);
    else if (b & HidNpadButton_A)
      key(Accept);
    else if (b & HidNpadButton_B)
      key(Back);
    else if (b & HidNpadButton_X)
      key(Refresh);
    else if (b & HidNpadButton_AnyLeft)
      key(Left);
    else if (b & HidNpadButton_AnyRight)
      key(Right);
    else if (b & HidNpadButton_AnyUp)
      key(Up);
    else if (b & HidNpadButton_AnyDown)
      key(Down);
    HidTouchScreenState ts = {};
    hidGetTouchScreenStates(&ts, 1);
    if (ts.count && !touched)
      tap(ts.touches[0].x * 1200 / 1280, ts.touches[0].y * 675 / 720);
    touched = ts.count > 0;
#endif
    SDL_Event ev;
    while (running && SDL_PollEvent(&ev)) {
      if (ev.type == SDL_QUIT) {
        exitReason = "sdl";
        running = false;
        break;
      }
      if (ev.type == SDL_WINDOWEVENT)
        dirty = true;
#ifndef __SWITCH__
      if (ev.type == SDL_MOUSEBUTTONDOWN)
        tap(ev.button.x, ev.button.y);
#endif
      if (ev.type == SDL_KEYDOWN && !ev.key.repeat)
        switch (ev.key.keysym.sym) {
        case SDLK_y:
          key(Pin);
          break;
        case SDLK_q:
          key(PrevTab);
          break;
        case SDLK_e:
          key(NextTab);
          break;
        case SDLK_MINUS:
          key(Search);
          break;
        case SDLK_PAGEUP:
          key(PrevPage);
          break;
        case SDLK_PAGEDOWN:
          key(NextPage);
          break;
        case SDLK_LEFT:
          key(Left);
          break;
        case SDLK_RIGHT:
          key(Right);
          break;
        case SDLK_UP:
          key(Up);
          break;
        case SDLK_DOWN:
          key(Down);
          break;
        case SDLK_RETURN:
          key(Accept);
          break;
        case SDLK_ESCAPE:
          key(Back);
          break;
        case SDLK_x:
          key(Refresh);
          break;
        }
    }
    if (!running)
      break;
    poll();
    if (dirty) {
      draw();
      dirty = false;
    }
    SDL_Delay(16);
  }
  shuttingDown = true;
  exitLog("HomeNX2 0.4.0", true);
  exitLog(exitReason);
  pairer.stop();
  exitLog("pairing closed");
  if (worker) {
    exitLog("waiting for worker");
    SDL_WaitThread(worker, nullptr);
    worker = nullptr;
  }
  exitLog("worker stopped");
#ifdef __SWITCH__
  if (!std::strcmp(exitReason, "plus") || !std::strcmp(exitReason, "back")) {
    ReleaseGate gate;
    exitLog("waiting for release");
    while (appletMainLoop()) {
      padUpdate(&pad);
      if (gate.update((padGetButtons(&pad) &
                       (HidNpadButton_Plus | HidNpadButton_B)) != 0,
                      SDL_GetTicks())) {
        exitLog("released");
        break;
      }
      SDL_Delay(10);
    }
  }
#endif
  SDL_DestroyTexture(art);
  SDL_DestroyRenderer(r);
  SDL_FreeSurface(canvas);
  SDL_DestroyTexture(frame);
  SDL_DestroyRenderer(display);
  exitLog("renderers closed");
  SDL_DestroyWindow(win);
  SDL_Quit();
  exitLog("SDL closed");
  curl_global_cleanup();
  exitLog("curl closed");
#ifdef __SWITCH__
  if (sockets)
    socketExit();
  exitLog("sockets closed");
  romfsExit();
  exitLog("romfs closed");
  exitLog(envIsNso() ? "NSO" : "NRO");
  exitLog(envHasNextLoad() ? "next-load available" : "no next-load");
#endif
  exitLog("return main");
  return 0;
}
