#pragma once
#include "json.hpp"
#include <algorithm>
#include <ctime>
#include <atomic>
#include <curl/curl.h>
inline std::atomic<bool> shuttingDown{false};
inline int stopTransfer(void *, curl_off_t, curl_off_t, curl_off_t,
                        curl_off_t) {
  return shuttingDown.load() ? 1 : 0;
}
#include <arpa/inet.h>
#include <fstream>
#include <memory>
#include <unordered_map>
#include <netdb.h>
using std::string;
using std::vector;
using J = nlohmann::json;
struct Entity {
  string id, name, state, unit, kind = "", temp = "";
  J attrs = J::object();
  string area, floor;
  string service;
  J params = J::object();
  string domain() const { return id.substr(0, id.find('.')); }
  bool control() const {
    if (state == "unavailable" || (state == "unknown" && domain()!="scene")) return false;
    auto d = domain();
    return d == "light" || d == "switch" || d == "fan" ||
      d == "input_boolean" || d == "climate" || d == "cover" ||
      d == "media_player" || d == "vacuum" || d == "scene" ||
      d == "automation" || d == "script";
  }

};
using Items = vector<Entity>;
inline string str(const J &j, const char *k, string alt = "") {
  auto it = j.find(k);
  return it != j.end() && it->is_string() ? it->get<string>() : alt;
}
inline Items parse(const J &data) {
  if (!data.is_array())
    throw std::runtime_error("Respuesta inesperada");
  Items out;
  for (auto &row : data) {
    auto id = str(row, "entity_id"), state = str(row, "state");
    if (id.empty() || id.size() > 255 || id.find('.') == string::npos ||
        id.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789.") !=
            string::npos ||
        state.empty())
      continue;
    auto a = row.find("attributes");
    out.push_back({id, a == row.end() ? id : str(*a, "friendly_name", id),
                   state,
                   a == row.end() ? "" : str(*a, "unit_of_measurement")});
    if (a != row.end() && a->is_object()) {
      out.back().attrs = *a;
      out.back().kind = str(*a, "device_class");
      auto t = a->find("current_temperature");
      if (id.rfind("weather.", 0) == 0)
        t = a->find("temperature");
      if (t != a->end() && t->is_number())
        out.back().temp = t->dump() + "°";
    }
  }
  std::stable_sort(out.begin(), out.end(),
                   [](auto &a, auto &b) { return a.id < b.id; });
  return out;
}
struct Api {
  string url, token, ca;
  static bool privateAddr(uint32_t ip) {
    auto a = ntohl(ip);
    return (a >> 24) == 10 || (a >> 20) == 0xac1 || (a >> 16) == 0xc0a8;
  }
  static bool localHost(const string &host) {
    auto cut = host.find(':');
    auto name = host.substr(0, cut);
    if (cut != string::npos) {
      auto port = host.substr(cut + 1);
      if (port.empty() || port.size() > 5 ||
          port.find_first_not_of("0123456789") != string::npos ||
          std::stoi(port) < 1 || std::stoi(port) > 65535)
        return false;
    }
    in_addr ip{};
    if (inet_pton(AF_INET, name.c_str(), &ip) == 1)
      return privateAddr(ip.s_addr);
    return name.size() > 6 && name.ends_with(".local") && name[0] != '.' &&
           name.find("..") == string::npos &&
           name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQR"
                                  "STUVWXYZ0123456789.-") == string::npos;
  }
  static string localMapping(const string &url) {
    if (!url.starts_with("http://"))
      return {};
    auto host = url.substr(7);
    if (!localHost(host))
      throw std::runtime_error("HTTP / LAN only");
    auto cut = host.find(':');
    auto name = host.substr(0, cut);
    if (!name.ends_with(".local"))
      return {};
    addrinfo hints{}, *list = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(name.c_str(), nullptr, &hints, &list) != 0 || !list)
      throw std::runtime_error("DNS .local (6) - Usa la IP LAN");
    std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> guard(list,
                                                             freeaddrinfo);
    for (auto i = list; i; i = i->ai_next) {
      if (i->ai_family != AF_INET || !i->ai_addr)
        continue;
      auto ip = reinterpret_cast<sockaddr_in *>(i->ai_addr)->sin_addr;
      char buf[INET_ADDRSTRLEN];
      if (privateAddr(ip.s_addr) && inet_ntop(AF_INET, &ip, buf, sizeof buf))
        return name + ":" +
               (cut == string::npos ? "80" : host.substr(cut + 1)) + ":" + buf;
    }
    throw std::runtime_error("HTTP / LAN only");
  }
  static Api load(const string &path, string ca) {
    std::ifstream in(path);
    if (!in)
      throw std::runtime_error("Falta servidor.json. Consulta la guía.");
    return from(J::parse(in, nullptr, false), ca);
  }
  static Api from(const J &j, string ca) {
    auto u = str(j, "url"), t = str(j, "token");
    if (u.ends_with('/'))
      u.pop_back();
    bool tls = u.starts_with("https://");
    auto host = u.substr(std::min(u.size(), size_t(tls ? 8 : 7)));
    if (host.empty() ||
        host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTU"
                               "VWXYZ0123456789.:-[]") != string::npos ||
        (!tls && !(u.starts_with("http://") && j.contains("permitir_http") &&
                   j["permitir_http"] == true && localHost(host))))
      throw std::runtime_error("Revisa la URL y el protocolo");
    if (t.empty() || t.size() > 4096 ||
        t.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwx"
                            "yz0123456789._~-") != string::npos)
      throw std::runtime_error("Revisa el token");
    return {u, t, ca};
  }
  struct Response {
    string data;
    bool full = false, oom = false;
    size_t limit = 32u * 1024 * 1024;
  };
  static size_t collect(char *p, size_t n, size_t m, void *data) {
    auto &r = *static_cast<Response *>(data);
    if (n && m > (r.limit - r.data.size()) / n) {
      r.full = true;
      return 0;
    }
    try {
      r.data.append(p, n * m);
    } catch (...) {
      r.oom = true;
      return 0;
    }
    return n * m;
  }
  static string reason(CURLcode e, const Response &r) {
    if (r.full)
      return "SIZE >32 MiB";
    if (r.oom)
      return "RAM";
    switch (e) {
    case CURLE_UNSUPPORTED_PROTOCOL:
      return "PROTOCOL";
    case CURLE_URL_MALFORMAT:
      return "URL";
    case CURLE_COULDNT_RESOLVE_HOST:
      return "DNS";
    case CURLE_COULDNT_CONNECT:
      return "TCP";
    case CURLE_OPERATION_TIMEDOUT:
      return "TIMEOUT";
    case CURLE_SSL_CONNECT_ERROR:
      return "TLS";
    case CURLE_PEER_FAILED_VERIFICATION:
      return "CERT";
    case CURLE_SSL_CACERT_BADFILE:
      return "CA";
    case CURLE_RECV_ERROR:
      return "RECV";
    case CURLE_GOT_NOTHING:
      return "EMPTY";
    case CURLE_PARTIAL_FILE:
      return "PARTIAL";
    default:
      return "CURL";
    }
  }
  J request(string path, string body = "", string *binary = nullptr) const {
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> h(curl_easy_init(),
                                                          curl_easy_cleanup);
    if (!h)
      throw std::runtime_error("Error de red");
    if (shuttingDown.load())
      throw std::runtime_error("Closing");
    auto c = h.get();
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, stopTransfer);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    auto mapping = localMapping(url);
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> pinned(
        nullptr, curl_slist_free_all);
    if (!mapping.empty()) {
      pinned.reset(curl_slist_append(nullptr, mapping.c_str()));
      if (!pinned ||
          curl_easy_setopt(c, CURLOPT_RESOLVE, pinned.get()) != CURLE_OK)
        throw std::runtime_error("DNS .local (6) - Usa la IP LAN");
    }
    auto headers =
        curl_slist_append(nullptr, ("Authorization: Bearer " + token).c_str());
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> guard(
        headers, curl_slist_free_all);
    if (!headers ||
        !curl_slist_append(headers, "Content-Type: application/json"))
      throw std::runtime_error("Memoria insuficiente");
    Response response;
    if(binary)response.limit=8u*1024*1024;
    const string stage = path == "/api/"         ? "API"
                         : path == "/api/states" ? "STATES"
                                                 : "SERVICE";
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 0L);
    curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, "gzip");
    curl_easy_setopt(c, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_1_1);
#ifdef __SWITCH__
    curl_easy_setopt(c, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4);
#endif
    curl_easy_setopt(c, CURLOPT_URL, (url + path).c_str());
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(c, CURLOPT_PROXY, "");
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(c, CURLOPT_CAINFO, ca.c_str());
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, collect);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &response);
    if (!body.empty())
      curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
    if (shuttingDown.load())
      throw std::runtime_error("Closing");
    auto status = curl_easy_perform(c);
#ifdef __SWITCH__
    // On libnx CAfile is an additional import. Retry only a failed CA import
    // using the platform trust store. Never retry a service call or a bad cert.
    if (!shuttingDown.load() && status == CURLE_SSL_CACERT_BADFILE &&
        body.empty() && response.data.empty()) {
      curl_easy_setopt(c, CURLOPT_CAINFO, static_cast<const char *>(nullptr));
      status = curl_easy_perform(c);
    }
#endif
    if (status != CURLE_OK)
      throw std::runtime_error(stage + " / " + reason(status, response) + " (" +
                               std::to_string(int(status)) + ")");
    long code = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    if (code != 200)
      throw std::runtime_error(stage + " / HTTP " + std::to_string(code));
    if(binary) { *binary=std::move(response.data);return nullptr; }
    if (path == "/api/template") {
      auto parsed = J::parse(response.data, nullptr, false);
      if (parsed.is_discarded()) throw std::runtime_error("AREAS / JSON");
      return parsed;
    }
    if (!body.empty())
      return nullptr;
    auto parsed = J::parse(response.data, nullptr, false);
    if (parsed.is_discarded())
      throw std::runtime_error(stage + " / JSON");
    return parsed;
  }
  void ping() const {
    auto info = request("/api/");
    if (str(info, "message").empty())
      throw std::runtime_error("API / NOT HA");
  }
  Items states() const {
    auto data = request("/api/states");
    if (!data.is_array())
      throw std::runtime_error("STATES / JSON");
    return parse(data);
  }
  void areas(Items &items) const {
    // HA resolves entity-level and device-level area assignments.
    const string tpl = R"HA({%- set ns = namespace(rows=[]) -%}
{%- for a in areas() -%}
{%- set ns.rows = ns.rows + [{'id': a, 'name': area_name(a), 'floor': floor_name(floor_id(a)) if floor_id is defined and floor_id(a) else '', 'entities': area_entities(a)}] -%}
{%- endfor -%}{{ ns.rows | to_json }})HA";
    auto rows = request("/api/template", J{{"template",tpl}}.dump());
    if (!rows.is_array()) throw std::runtime_error("AREAS / JSON");
    std::unordered_map<string,std::pair<string,string>> map;
    for (auto &r: rows) if(r.is_object() && r.contains("entities") && r["entities"].is_array())
      for(auto &id:r["entities"]) if(id.is_string()) map[id.get<string>()]={str(r,"name",str(r,"id")),str(r,"floor")};
    for(auto &e:items) if(auto it=map.find(e.id);it!=map.end()) {e.area=it->second.first;e.floor=it->second.second;}
  }
  string snapshot(const Entity &e) const {
    if(e.domain()!="camera")throw std::runtime_error("Camera only");
    string bytes; request("/api/camera_proxy/"+e.id,"",&bytes);return bytes;
  }
  J history(const Entity &e,int hours=24,std::time_t end=std::time(nullptr)) const {
    hours=std::clamp(hours,1,24);
    auto utc=[](std::time_t t){
      std::tm tm{};char text[32]{};
      if(!gmtime_r(&t,&tm)||!std::strftime(text,sizeof text,"%Y-%m-%dT%H:%M:%SZ",&tm))throw std::runtime_error("Invalid history date");
      return string(text);
    };
    return request("/api/history/period/"+utc(end-hours*3600)+"?filter_entity_id="+e.id+"&end_time="+utc(end)+"&minimal_response&no_attributes");
  }
  void lightsOff(const vector<string> &ids) const {
    if(ids.empty())return;
    for(auto &id:ids)if(!id.starts_with("light."))throw std::runtime_error("Lights only");
    request("/api/services/light/turn_off",J{{"entity_id",ids}}.dump());
  }
  void change(const Entity &e) const {
    if (!e.control())
      throw std::runtime_error("Solo lectura");
    J body = e.params;
    body["entity_id"] = e.id;
    request("/api/services/" + e.domain() + "/" +
            (e.service.empty() ? (e.state == "on" ? "turn_off" : "turn_on") : e.service), body.dump());
  }
};
