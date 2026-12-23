#pragma once
#include "api.hpp"
#include <mutex>

enum class NoticeStatus { Loading, Ready, Unavailable, Disconnected };
struct Notice {
  string id,title,message,created;
  bool operator==(const Notice&) const = default;
};
struct NoticeSnapshot {
  NoticeStatus status=NoticeStatus::Loading;
  vector<Notice> rows;
  bool operator==(const NoticeSnapshot&) const = default;
};
inline string boundedNoticeText(string value,size_t max){
  if(value.size()>max){
    size_t n=max;
    while(n && (static_cast<unsigned char>(value[n])&0xc0)==0x80)--n;
    value.resize(n);
    value+="…";
  }
  for(char &c:value)if(static_cast<unsigned char>(c)<32 && c!='\n' && c!='\t')c=' ';
  return value;
}
inline vector<Notice> parseNotices(const J &result){
  vector<Notice> out;
  if(!result.is_array())return out;
  for(auto &row:result){
    if(!row.is_object())continue;
    auto id=str(row,"notification_id");
    if(id.empty()||id.size()>512)continue;
    out.push_back({id,boundedNoticeText(str(row,"title"),256),boundedNoticeText(str(row,"message"),8192),boundedNoticeText(str(row,"created_at"),128)});
  }
  std::stable_sort(out.begin(),out.end(),[](auto &a,auto &b){return a.created>b.created;});
  if(out.size()>100)out.resize(100);
  return out;
}
// Only the network thread writes; the render thread reads copies.
struct NotificationInbox {
  std::mutex guard;
  NoticeSnapshot value;
  std::atomic<unsigned> revision{0};
  std::atomic<bool> requested{true};
  NoticeSnapshot snapshot(){std::lock_guard lock(guard);return value;}
  void publish(NoticeSnapshot next){
    std::lock_guard lock(guard);
    if(value!=next){value=std::move(next);++revision;}
  }
  void status(NoticeStatus s){
    auto old=snapshot();old.status=s;publish(std::move(old));
  }
  void reset(){publish({});requested=true;}
  void update(const J &reply){
    if(reply.contains("success") && reply["success"]==true && reply.contains("result") && reply["result"].is_array())
      publish({NoticeStatus::Ready,parseNotices(reply["result"])});
    else publish({NoticeStatus::Unavailable,{}});
  }
};
