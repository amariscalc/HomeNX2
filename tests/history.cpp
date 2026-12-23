#include "history.hpp"
#include <cassert>
int main(){
  assert(historyTimestamp("1970-01-01T00:00:00Z")==0);
  assert(historyTimestamp("2026-12-23T12:00:00.500+01:00")==historyTimestamp("2026-12-23T11:00:00.500Z"));
  assert(historyTimestamp("2026-12-23T07:30:00-03:30")==historyTimestamp("2026-12-23T11:00:00Z"));
  assert(!historyTimestamp("2026-02-29T11:00:00Z"));
  assert(!historyTimestamp("2026-12-23T11:00:00"));
  assert(!historyTimestamp("2026-12-23T11:00:00+02:99"));
  auto data=J::parse(R"([[{"state":"1","last_changed":"2026-12-23T11:00:00Z"},{"state":"unavailable"},{"state":"2","last_changed":"2026-12-23T11:30:00Z"}]])");
  auto a=parseHistory(data);assert(a.timed&&a.values.size()==2&&a.times[1]-a.times[0]==1800);
  data[0][2]["last_changed"]="invalid";
  a=parseHistory(data);assert(!a.timed&&a.values.size()==2);
  assert(parseHistory(J::array()).values.empty());
}
