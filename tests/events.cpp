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
  while(w.inbox.snapshot().status!=NoticeStatus::Ready && SDL_GetTicks()-start<10000)SDL_Delay(20);
  auto notices=w.inbox.snapshot();
  bool ok=w.connected.load() && w.changed.load() && notices.status==NoticeStatus::Ready && notices.rows.size()==1 && notices.rows[0].id=="backup";
  w.inbox.requested=true;
  while(!w.inbox.snapshot().rows.empty() && SDL_GetTicks()-start<10000)SDL_Delay(20);
  ok=ok && w.inbox.snapshot().status==NoticeStatus::Ready && w.inbox.snapshot().rows.empty();
  w.close();curl_global_cleanup();
  return ok?0:1;
}
