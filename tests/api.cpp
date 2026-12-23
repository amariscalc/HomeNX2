#include "api.hpp"
#include <cassert>
int main(int argc, char **argv) {
  curl_global_init(CURL_GLOBAL_DEFAULT);
  auto api = Api::from(J{{"url", argv[1]}, {"token", "fixture"}}, argv[2]);
  api.ping();
  Api::Response r;
  char byte = 0;
  assert(Api::collect(&byte, 1, Api::Response::limit + 1, &r) == 0 && r.full);
  assert(Api::reason(CURLE_WRITE_ERROR, r) == "SIZE >32 MiB");
  assert(Api::reason(CURLE_COULDNT_CONNECT, {}) == "TCP");
  assert(Api::reason(CURLE_COULDNT_RESOLVE_HOST, {}) == "DNS");
  auto rows = api.states();
  assert(rows.size() == 2 && rows[0].name == "Salón" && rows[1].unit == "°C");
  assert(rows[0].control() && !rows[1].control());
  api.change(rows[0]);
  assert(api.states()[0].state == "off");
  int refused = 0;
  try {
    api.change(rows[1]);
  } catch (...) {
    ++refused;
  }
  try {
    Api::from(J{{"url", "http://localhost"}, {"token", "test"}}, "");
  } catch (...) {
    ++refused;
  }
  try {
    Api::from(J{{"url", "https://localhost"}, {"token", "test\r\n"}}, "");
  } catch (...) {
    ++refused;
  }
  api.token = "bad";
  try {
    api.ping();
  } catch (const std::runtime_error &e) {
    if (string(e.what()) == "API / HTTP 401")
      ++refused;
  }
  api.ca = "romfs/cacert.pem";
  try {
    api.states();
  } catch (const std::runtime_error &e) {
    if (string(e.what()) == "STATES / CERT (60)")
      ++refused;
  }
  assert(refused == 5);
  curl_global_cleanup();
}
