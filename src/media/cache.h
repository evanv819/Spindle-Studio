#pragma once
#include "search.h"

namespace spindle {
// Worker-only decoded artwork cache. Keep no listening history on flash.
struct CoverEntry {
  char artist[TextSize], term[TextSize];
  bool byAlbum;
  uint32_t lastUse;
  uint16_t label[FramePixels], thumbnail[Thumb*Thumb];
};
class CoverCache {
  CoverEntry* slots=nullptr;
  size_t count=0;
  uint32_t stamp=0;
public:
  void init(CoverEntry* entries,size_t size) {
    slots=entries;
    count=entries?size:0;
    for (size_t i=0;i<count;++i) slots[i].lastUse=0;
  }
  bool restore(const Lookup& q,uint16_t* label,uint16_t* thumb) {
    for (size_t i=0;i<count;++i) {
      auto& s=slots[i];
      if (!s.lastUse || s.byAlbum!=q.byAlbum() || strcmp(s.artist,q.artist) || strcmp(s.term,q.term())) continue;
      memcpy(label,s.label,sizeof(s.label));
      memcpy(thumb,s.thumbnail,sizeof(s.thumbnail));
      s.lastUse=++stamp;
      return true;
    }
    return false;
  }
  void remember(const Lookup& q,const uint16_t* label,const uint16_t* thumb) {
    if (!count) return;
    size_t oldest=0;
    for (size_t i=1;i<count;++i) if (slots[i].lastUse<slots[oldest].lastUse) oldest=i;
    auto& s=slots[oldest];
    memcpy(s.artist,q.artist,TextSize);
    memcpy(s.term,q.term(),TextSize);
    s.byAlbum=q.byAlbum();
    memcpy(s.label,label,sizeof(s.label));
    memcpy(s.thumbnail,thumb,sizeof(s.thumbnail));
    s.lastUse=++stamp;
  }
};
}
