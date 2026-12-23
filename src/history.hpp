#pragma once
#include "api.hpp"
#include <chrono>
#include <optional>
#include <cmath>
#include <ctime>
// Parse RFC 3339 timestamps from HA; no assumptions about device or console timezone.
inline std::optional<double> historyTimestamp(const string &s){
  auto digits=[&](size_t i,int n)->int{
    if(i+size_t(n)>s.size())return -1;int v=0;
    for(int j=0;j<n;j++){unsigned char c=s[i+j];if(c<'0'||c>'9')return -1;v=v*10+c-'0';}return v;
  };
  if(s.size()<20||s[4]!='-'||s[7]!='-'||(s[10]!='T'&&s[10]!=' ')||s[13]!=':'||s[16]!=':')return {};
  int y=digits(0,4),m=digits(5,2),d=digits(8,2),h=digits(11,2),min=digits(14,2),sec=digits(17,2);
  if(y<1970||m<1||d<1||h<0||h>23||min<0||min>59||sec<0||sec>59)return {};
  using namespace std::chrono;
  year_month_day date{year{y},month{unsigned(m)},day{unsigned(d)}};
  if(!date.ok())return {};
  size_t p=19;double frac=0,place=.1;
  if(p<s.size()&&s[p]=='.'){++p;size_t first=p;while(p<s.size()&&s[p]>='0'&&s[p]<='9'){frac+=(s[p++]-'0')*place;place*=.1;}if(p==first)return {};}
  int offset=0;
  if(p<s.size()&&(s[p]=='+'||s[p]=='-')){
    if(p+6!=s.size()||s[p+3]!=':')return {};
    int oh=digits(p+1,2),om=digits(p+4,2);
    if(oh<0||oh>23||om<0||om>59)return {};
    offset=(oh*60+om)*60*(s[p]=='+'?1:-1);p+=6;
  } else if(p<s.size()&&(s[p]=='Z'||s[p]=='z'))++p;
  else return {};
  if(p!=s.size())return {};
  return double(duration_cast<seconds>(sys_days(date).time_since_epoch()).count())+h*3600+min*60+sec+frac-offset;
}
struct HistorySeries {
  vector<double> values,times;
  bool timed=false;
};
inline HistorySeries parseHistory(const J &data){
  HistorySeries out;
  if(!data.is_array()||data.empty()||!data[0].is_array())return out;
  bool complete=true;
  for(auto &row:data[0]){
    auto val=str(row,"state");char *end=nullptr;double x=strtod(val.c_str(),&end);
    if(end==val.c_str()||*end||!std::isfinite(x))continue;
    auto t=historyTimestamp(str(row,"last_changed",str(row,"last_updated")));
    if(!t)complete=false;
    out.values.push_back(x);out.times.push_back(t.value_or(0));
  }
  out.timed=complete&&!out.values.empty()&&std::is_sorted(out.times.begin(),out.times.end());
  return out;
}
