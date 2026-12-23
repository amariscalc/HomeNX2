#include "notices.hpp"
#include <cassert>
int main(){
  NotificationInbox n;
  n.update(J{{"success",true},{"result",J::array({
    J{{"notification_id","old"},{"title",nullptr},{"message","Hola"},{"created_at","2026-12-22T00:00:00Z"}},
    J{{"notification_id","new"},{"title","Notice"},{"message",std::string(8191,'a')+"áXXX"},{"created_at","2026-12-23T00:00:00Z"}},
    J{{"message","missing id"}}
  })}});
  auto s=n.snapshot();assert(s.status==NoticeStatus::Ready&&s.rows.size()==2&&s.rows[0].id=="new");
  assert(s.rows[0].message.ends_with("…")&&s.rows[1].title.empty());
  n.status(NoticeStatus::Disconnected);assert(n.snapshot().rows.size()==2);
  n.update(J{{"success",false}});assert(n.snapshot().status==NoticeStatus::Unavailable&&n.snapshot().rows.empty());
  n.reset();assert(n.snapshot().status==NoticeStatus::Loading);
}
