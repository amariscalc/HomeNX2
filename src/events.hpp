#pragma once
#include "api.hpp"
#include "notices.hpp"
#include <SDL2/SDL.h>
// Optional event hints: all mutations and authoritative state reads still use REST.
// Older libcurl builds (including some Switch portlibs) transparently fall back.
struct EventWatcher {
  std::atomic<bool> stop{false}, changed{false}, connected{false};
  SDL_Thread *thread=nullptr;
  Api api;
  NotificationInbox inbox;
  static bool supported(){
#if LIBCURL_VERSION_NUM >= 0x075600
    for(auto p=curl_version_info(CURLVERSION_NOW)->protocols;p && *p;++p)
      if(!std::strcmp(*p,"wss"))return true;
#endif
    return false;
  }
#if LIBCURL_VERSION_NUM >= 0x075600
  static int abortTransfer(void *ptr,curl_off_t,curl_off_t,curl_off_t,curl_off_t){
    return static_cast<EventWatcher*>(ptr)->stopping()?1:0;
  }
  bool stopping() const {return stop.load()||shuttingDown.load();}
  bool send(CURL *c,const J &msg) {
    auto data=msg.dump();
    size_t off=0;Uint32 start=SDL_GetTicks();
    while(!stopping() && SDL_GetTicks()-start<5000){
      size_t n=0;auto result=curl_ws_send(c,data.data()+off,data.size()-off,&n,0,CURLWS_TEXT);
      off+=n;if(result!=CURLE_OK && result!=CURLE_AGAIN)return false;
      if(off==data.size() && result==CURLE_OK)return true;
      SDL_Delay(20);
    }
    return false;
  }
  void session(){
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> h(curl_easy_init(),curl_easy_cleanup);
    if(!h)return;
    auto c=h.get();
    auto mapping=Api::localMapping(api.url);
    std::unique_ptr<curl_slist,decltype(&curl_slist_free_all)> pinned(nullptr,curl_slist_free_all);
    if(!mapping.empty()){
      pinned.reset(curl_slist_append(nullptr,mapping.c_str()));
      if(!pinned || curl_easy_setopt(c,CURLOPT_RESOLVE,pinned.get())!=CURLE_OK)return;
    }
    string url=(api.url.starts_with("https://")?"wss://"+api.url.substr(8):"ws://"+api.url.substr(7))+"/api/websocket";
    curl_easy_setopt(c,CURLOPT_URL,url.c_str());
    curl_easy_setopt(c,CURLOPT_CONNECT_ONLY,2L);
    curl_easy_setopt(c,CURLOPT_SSL_VERIFYPEER,1L);
    curl_easy_setopt(c,CURLOPT_SSL_VERIFYHOST,2L);
    curl_easy_setopt(c,CURLOPT_CAINFO,api.ca.c_str());
    curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,0L);
    curl_easy_setopt(c,CURLOPT_PROXY,"");
    curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,5L);
    curl_easy_setopt(c,CURLOPT_TIMEOUT,8L);
    curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,abortTransfer);
    curl_easy_setopt(c,CURLOPT_XFERINFODATA,this);
    curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);
    auto code=curl_easy_perform(c);
    if(code!=CURLE_OK)return;
    string message;int phase=0,id=2,noticeId=0;Uint32 started=SDL_GetTicks(),ping=started,lastPong=started,noticeSent=0;
    while(!stopping()){
      auto now=SDL_GetTicks();
      if(phase<3 && now-started>8000)return;
      if(phase==3 && now-lastPong>65000)return;
      if(phase==3 && noticeId && now-noticeSent>8000){noticeId=0;inbox.status(NoticeStatus::Unavailable);}
      if(phase==3 && !noticeId && (inbox.requested.exchange(false)||now-noticeSent>30000)){
        noticeId=++id;noticeSent=now;if(!send(c,J{{"id",noticeId},{"type","persistent_notification/get"}}))return;
      }
      if(phase==3 && now-ping>25000){if(!send(c,J{{"id",++id},{"type","ping"}}))return;ping=now;}
      char buf[8192];size_t n=0;const curl_ws_frame *meta=nullptr;
      auto res=curl_ws_recv(c,buf,sizeof buf,&n,&meta);
      if(res==CURLE_AGAIN){SDL_Delay(40);continue;}
      if(res!=CURLE_OK || !meta || (meta->flags&CURLWS_CLOSE))return;
      if(meta->flags&(CURLWS_PING|CURLWS_PONG))continue;
      if(message.size()+n>1024*1024)return;
      message.append(buf,n);
      if(meta->bytesleft || (meta->flags&CURLWS_CONT))continue;
      auto j=J::parse(message,nullptr,false);message.clear();
      if(!j.is_object())continue;
      auto type=str(j,"type");
      if(phase==0 && type=="auth_required"){if(!send(c,J{{"type","auth"},{"access_token",api.token}}))return;phase=1;}
      else if(phase==1 && type=="auth_ok"){if(!send(c,J{{"id",1},{"type","subscribe_events"},{"event_type","state_changed"}}))return;phase=2;}
      else if(type=="auth_invalid")return;
      else if(phase==2 && type=="result" && j.contains("id") && j["id"]==1){
        phase=3;connected=j.contains("success") && j["success"]==true;lastPong=now;inbox.requested=true;
      } else if(phase==3 && type=="result" && noticeId && j.contains("id") && j["id"]==noticeId){noticeId=0;inbox.update(j);}
      else if(phase==3 && type=="pong")lastPong=now;
      else if(phase==3 && type=="event" && j.contains("id") && j["id"]==1)changed=true;
    }
  }
#endif
  static int run(void *ptr){
    auto &w=*static_cast<EventWatcher*>(ptr);
#if LIBCURL_VERSION_NUM >= 0x075600
    while(!w.stopping()){
      try {w.session();}catch(...){}
      w.connected=false;w.inbox.status(NoticeStatus::Disconnected);
      for(int i=0;i<150 && !w.stopping();i++)SDL_Delay(100);
    }
#endif
    w.connected=false;return 0;
  }
  void start(const Api &a){
    if(thread)return;
    if(!supported()){inbox.publish({NoticeStatus::Unavailable,{}});return;}
    inbox.reset();api=a;stop=false;changed=false;connected=false;
    thread=SDL_CreateThread(run,"ha-events",this);
  }
  void close(){
    stop=true;
    if(thread){SDL_WaitThread(thread,nullptr);thread=nullptr;}
    connected=false;changed=false;api={};inbox.reset();
  }
};
