#pragma once
#include <ArduinoJson.h>
#include <string>
#include <cctype>
#include "images.h"
namespace spindle {
struct Lookup {
  uint32_t id;
  char artist[TextSize], album[TextSize], title[TextSize];
  uint32_t since=0;
  bool byAlbum() const { return album[0]; }
  const char* term() const { return byAlbum() ? album : title; }
};
inline std::string encode(const std::string& text) {
  constexpr char hex[]="0123456789ABCDEF";
  std::string out;
  for (unsigned char c:text) {
    if (isalnum(c) || c=='-' || c=='.' || c=='_') out+=c;
    else if (c==' ') out+='+';
    else { out+='%'; out+=hex[c>>4]; out+=hex[c&15]; }
  }
  return out;
}
// YouTube often appends credits or video labels absent in the catalog.
inline std::string cleanTerm(const std::string& input,bool artist) {
  std::string lower=input;
  for (char& ch:lower) ch=char(tolower((unsigned char)ch));
  size_t n=input.size();
  for (auto suffix:{" (feat."," [feat."," feat. "," (ft. "," (official"," [official",
                    " (lyrics"," [lyrics"," (audio)"," (visualizer)"," - topic"}) {
    auto at=lower.find(suffix);
    if (at!=0 && at<n) n=at;
  }
  if (artist) {
    auto sep=lower.find(", ");
    if (sep!=lower.npos && sep>=3) n=std::min(n,sep);
  }
  return input.substr(0,n);
}
inline std::string searchUrl(const Lookup& q,bool apple,const char* country) {
  auto words=encode(cleanTerm(q.artist,true)+" "+cleanTerm(q.term(),false));
  if (apple) return "https://itunes.apple.com/search?term="+words+"&media=music&entity="+
    (q.byAlbum()?"album":"song")+"&country="+country+"&limit=5";
  return std::string("https://api.deezer.com/search")+(q.byAlbum()?"/album":"")+"?q="+words+"&limit=5";
}
inline std::string key(const char* value) {
  std::string result;
  for (const unsigned char* p=(const unsigned char*)value; *p; ++p)
    if (*p>=128 || isalnum(*p)) result+=char(tolower(*p));
  return result;
}
inline int matchScore(const std::string& a,const std::string& b) {
  if (a.empty() || b.empty()) return 0;
  if (a==b) return 3;
  if (std::min(a.size(),b.size())>=3 &&
      (a.find(b)!=a.npos || b.find(a)!=b.npos)) return 1;
  return 0;
}
inline std::string selectCover(const Lookup& q,bool apple,const JsonDocument& doc) {
  int best=0;
  std::string url;
  for (JsonVariantConst item : doc[apple?"results":"data"].as<JsonArrayConst>()) {
    auto artist=apple ? item["artistName"] : item["artist"]["name"];
    auto name=item[apple ? (q.byAlbum()?"collectionName":"trackName") : "title"];
    auto pic=apple ? item["artworkUrl100"] : q.byAlbum()?item["cover_medium"]:item["album"]["cover_medium"];
    int a=matchScore(key(cleanTerm(q.artist,true).c_str()),key(artist|""));
    int b=matchScore(key(cleanTerm(q.term(),false).c_str()),key(name|""));
    std::string candidate=pic|"";
    if (a && b && a+b>best && candidate.rfind("https://",0)==0) {
      best=a+b; url=candidate;
    }
  }
  auto i=url.rfind("100x100");
  if (apple && i!=url.npos) url.replace(i,7,"200x200");
  return url;
}
}
