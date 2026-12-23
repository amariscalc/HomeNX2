#include "events.hpp"
#include <cassert>
int main(int argc,char **argv){
  assert(argc==3);
  assert(curl_global_init(CURL_GLOBAL_DEFAULT)==0);
  if(!EventWatcher::supported()){curl_global_cleanup();return 77;}
  EventWatcher w;
  w.start(Api::from(J{{"url",argv[1]},{"token","fixture"}},argv[2]));
  auto start=SDL_GetTicks();
  while(!w.changed.load() && SDL_GetTicks()-start<10000)SDL_Delay(20);
  bool ok=w.connected.load() && w.changed.load();
  w.close();curl_global_cleanup();
  return ok?0:1;
}
