// ============================================================
//  firmware/gateway/src/rules.cpp — DayDial activity rules (Pornpipat)
//  ดูคำอธิบายการออกแบบใน docs/rules.md
// ============================================================
#include "rules.h"
#include <string.h>

namespace daydial {

// ════════════════════ ตารางชื่อ / กลุ่ม / ลำดับ ════════════════════
struct ActInfo { const char* name; Group group; uint8_t prio; };

static const ActInfo ACT_INFO[(int)Act::Count] = {
  /* Unknown     */ {"unknown",   Group::Other,         8},
  /* Private     */ {"private",   Group::Other,         1},
  /* Gym         */ {"gym",       Group::Outside,       2},
  /* ClassManual */ {"class",     Group::Study,         2},
  /* Shower      */ {"shower",    Group::Other,         3},
  /* Sleeping    */ {"sleeping",  Group::Sleep,         4},
  /* Nap         */ {"nap",       Group::Sleep,         4},
  /* BedRest     */ {"bed_rest",  Group::Other,         5},
  /* Eating      */ {"eating",    Group::Eating,        6},
  /* Reading     */ {"reading",   Group::Study,         6},
  /* Game        */ {"game",      Group::Entertainment, 6},
  /* Video       */ {"video",     Group::Entertainment, 6},
  /* ClassPc     */ {"class",     Group::Study,         6},
  /* Work        */ {"work",      Group::Study,         6},
  /* Social      */ {"social",    Group::Entertainment, 6},
  /* Computer    */ {"computer",  Group::Study,         6},
  /* Phone       */ {"phone",     Group::Entertainment, 6},
  /* Desk        */ {"desk",      Group::Other,         6},
  /* Outside     */ {"outside",   Group::Outside,       7},
  /* Away        */ {"away",      Group::Other,         8},
};

static const char* GROUP_NAMES[(int)Group::Count] = {
  "sleep", "study", "entertainment", "eating", "outside", "other"};
static const int GROUP_ANGLES[(int)Group::Count] = {15, 45, 75, 105, 135, 165};

static inline int idx(Act a) { return (int)a < (int)Act::Count ? (int)a : 0; }

const char* actName(Act a)     { return ACT_INFO[idx(a)].name; }
Group       actGroup(Act a)    { return ACT_INFO[idx(a)].group; }
uint8_t     actPriority(Act a) { return ACT_INFO[idx(a)].prio; }
const char* groupName(Group g) { return (int)g < (int)Group::Count ? GROUP_NAMES[(int)g] : "other"; }
int         groupAngle(Group g){ return (int)g < (int)Group::Count ? GROUP_ANGLES[(int)g] : 165; }

const char* alertName(AlertType t) {
  switch (t) {
    case AlertType::SittingTooLong:       return "sitting_too_long";
    case AlertType::EntertainmentTooLong: return "entertainment_too_long";
    case AlertType::TooDarkReading:       return "too_dark_reading";
    default:                              return "unknown";
  }
}

uint16_t labelBit(const char* c) {
  if (!c) return 0;
  if (!strcmp(c, "person"))     return L_PERSON;
  if (!strcmp(c, "book"))       return L_BOOK;
  if (!strcmp(c, "keyboard"))   return L_KEYBOARD;
  if (!strcmp(c, "mouse"))      return L_MOUSE;
  if (!strcmp(c, "laptop"))     return L_LAPTOP;
  if (!strcmp(c, "cell phone")) return L_PHONE;
  if (!strcmp(c, "cup"))        return L_CUP;
  if (!strcmp(c, "bowl"))       return L_BOWL;
  return 0;
}

PcCat pcCatFromString(const char* s) {
  if (!s || !*s)               return PcCat::None;
  if (!strcmp(s, "game"))      return PcCat::Game;
  if (!strcmp(s, "video"))     return PcCat::Video;
  if (!strcmp(s, "class"))     return PcCat::Class;
  if (!strcmp(s, "work"))      return PcCat::Work;
  if (!strcmp(s, "social"))    return PcCat::Social;
  return PcCat::Other;
}

// Nap ถูกปิดชื่อจาก Sleeping ตอนปิด event → เวลาเทียบ "กิจกรรมเดียวกัน" ให้ถือเป็นตัวเดียวกัน
static inline Act baseAct(Act a) { return a == Act::Nap ? Act::Sleeping : a; }

// ════════════════════ Decider ════════════════════
Decider::Decider(const Config& cfg) : cfg_(cfg) {
  memset(lastAlert_, 0, sizeof(lastAlert_));
  memset(&held_, 0, sizeof(held_));
  memset(hist_, 0, sizeof(hist_));
  if (cfg_.windowSize > 8) cfg_.windowSize = 8;
  if (cfg_.windowSize == 0) cfg_.windowSize = 1;
  if (cfg_.windowAgree > cfg_.windowSize) cfg_.windowAgree = cfg_.windowSize;
}

void Decider::restore(Act act, int64_t since, uint32_t nextEventNo) {
  // private / manual ไม่ถูกจำข้ามการบูต (สเปก: บูตแล้ว private=false)
  if (actPriority(act) <= 2) act = Act::Unknown;
  cur_ = baseAct(act);
  curSince_ = since;
  curTags_ = 0;
  if (nextEventNo > nextNo_) nextNo_ = nextEventNo;
}

bool Decider::fresh(bool seen, int64_t ts, int64_t now) const {
  return seen && now - ts <= cfg_.freshS && ts - now <= cfg_.freshS;
}

bool Decider::roomDark(int64_t now) const {
  return fresh(lightSeen_, lightTs_, now) && lightRaw_ <= cfg_.ldrDarkMax;
}

// ── อินพุต ──
void Decider::onBed(int64_t ts, bool onBed, uint32_t vib, bool showerOn) {
  if (bedSeen_ && ts < bedTs_) return;                      // ข้อความเก่า (backlog) ไม่ใช้ตัดสิน
  bool gap = !bedSeen_ || ts - bedTs_ > cfg_.freshS;        // ข้อมูลขาดช่วง → เริ่มนับนิ่งใหม่
  if (onBed) {
    if (gap || !onBed_) { onBedSince_ = ts; quietSince_ = ts; }
    if (vib > 0) quietSince_ = ts;                          // ขยับล่าสุด
  } else {
    onBedSince_ = quietSince_ = 0;
  }
  if (showerOn != showerOn_) forceEval_ = true;             // ผู้ใช้กดเอง เปลี่ยนทันที
  bedSeen_ = true; bedTs_ = ts; onBed_ = onBed; showerOn_ = showerOn;
}

void Decider::onCam(int64_t ts, uint16_t labels) {
  camSeen_ = true; camTs_ = ts; labels_ = labels;
}

void Decider::onPc(int64_t ts, PcCat cat) {
  pcSeen_ = true; pcTs_ = ts; pcCat_ = cat;
}

void Decider::onPhone(int64_t checkedTs, bool valid, int64_t missingS) {
  phoneValid_ = valid; phoneTs_ = checkedTs; phoneMissingS_ = missingS;
}

void Decider::onDesk(int64_t ts, bool valid, bool present) {
  deskSeen_ = true; deskTs_ = ts; deskValid_ = valid; deskPresent_ = present;
  if (!valid) return;
  // alert นั่งนาน: นับจากที่ ultrasonic เห็นคน · ไม่เห็นต่อเนื่อง sitLeaveS = ลุกจริง
  if (present) {
    if (!sitStart_) sitStart_ = ts;
    sitAbsentSince_ = 0;
  } else {
    if (!sitAbsentSince_) sitAbsentSince_ = ts;
    if (ts - sitAbsentSince_ >= cfg_.sitLeaveS) sitStart_ = 0;
  }
}

void Decider::onLight(int64_t ts, int raw) {
  lightSeen_ = true; lightTs_ = ts; lightRaw_ = raw;
}

void Decider::setPrivate(bool on) {
  if (on != private_) forceEval_ = true;
  private_ = on;
}

void Decider::setManual(Act act, bool on) {
  if (act != Act::Gym && act != Act::ClassManual) return;
  Act next = on ? act : (manual_ == act ? Act::Unknown : manual_);
  if (next != manual_) forceEval_ = true;
  manual_ = next;
}

// ── ตัดสินหนึ่งครั้ง ตามลำดับข้อ 5.1 (เจอแล้วหยุด) ──
Act Decider::evaluate(int64_t now, uint8_t& tags) const {
  tags = 0;
  // 1–3: ผู้ใช้สั่งเอง
  if (private_) return Act::Private;
  if (manual_ != Act::Unknown) return manual_;
  const bool bedF = fresh(bedSeen_, bedTs_, now);
  if (bedF && showerOn_) return Act::Shower;

  // 4–5: เตียง (ทำงานได้แม้โน้ตบุ๊กดับ)
  if (bedF && onBed_) {
    int64_t need = roomDark(now) ? cfg_.sleepQuietDarkS : cfg_.sleepQuietS;
    return (now - quietSince_ >= need) ? Act::Sleeping : Act::BedRest;
  }

  // 6: โต๊ะ
  const bool camF   = fresh(camSeen_, camTs_, now);
  const bool deskF  = deskSeen_ && deskValid_ && now - deskTs_ <= cfg_.freshS;
  const bool deskIn = deskF && deskPresent_;
  const bool pcF    = fresh(pcSeen_, pcTs_, now);
  Act pcAct = Act::Computer;
  if (pcF) {
    switch (pcCat_) {
      case PcCat::Game:   pcAct = Act::Game;    break;
      case PcCat::Video:  pcAct = Act::Video;   break;
      case PcCat::Class:  pcAct = Act::ClassPc; break;
      case PcCat::Work:   pcAct = Act::Work;    break;
      case PcCat::Social: pcAct = Act::Social;  break;
      default: break;
    }
  }

  if (camF && (labels_ & L_PERSON)) {
    const uint16_t L = labels_;
    const bool screen = L & (L_KEYBOARD | L_MOUSE | L_LAPTOP);
    Act found[4];
    uint8_t n = 0;
    // ถ้วยอย่างเดียวข้างคอม/หนังสือมักเป็นกาแฟ ไม่นับว่ากิน · ชาม = กินเสมอ
    if ((L & L_BOWL) || ((L & L_CUP) && !screen && !(L & L_BOOK))) found[n++] = Act::Eating;
    if (L & L_BOOK)                    found[n++] = Act::Reading;
    if (screen)                        found[n++] = pcAct;
    if ((L & L_PHONE) && !(L & L_BOOK)) found[n++] = Act::Phone;
    if (n > 1) tags |= TAG_MULTITASK;
    return n ? found[0] : Act::Desk;
  }

  if (deskIn) {
    // กล้องไม่เห็นคน (หรือกล้อง/โน้ตบุ๊กดับ) แต่ ultrasonic เห็น
    if (!camF && pcF && pcCat_ != PcCat::None && pcCat_ != PcCat::Other) return pcAct;
    return Act::Desk;
  }

  // 7–8: ไม่มีคนที่โต๊ะ (เตียงว่างหรือไม่รู้)
  if (deskF) {
    const bool phoneF = phoneValid_ && now - phoneTs_ <= cfg_.phoneStaleS;
    if (phoneF && phoneMissingS_ > cfg_.outsideMissingS) return Act::Outside;
    return Act::Away;
  }
  return Act::Unknown;
}

// sleep ที่เริ่มกลางวันและสั้นกว่า 90 นาที = nap
Act Decider::finalAct(Act a, int64_t start, int64_t end) const {
  if (a != Act::Sleeping || end - start >= cfg_.napMaxS) return a;
  int64_t local = start + cfg_.tzOffsetS;
  int hour = (int)(((local % 86400) + 86400) % 86400 / 3600);
  return (hour >= cfg_.napFromHour && hour < cfg_.napToHour) ? Act::Nap : a;
}

void Decider::emit(const Event& e, Output& out) {
  if (out.nEvents < Output::MAX_EVENTS) out.events[out.nEvents++] = e;
  hist_[histPos_] = e;
  histPos_ = (histPos_ + 1) % HIST;
  if (histLen_ < HIST) histLen_++;
}

// ย้อนเวลาเริ่มนอนไปที่ t: ตัดปลาย event ที่ทับ (held แก้ได้เลย, ที่ส่งแล้วออก rev ใหม่)
void Decider::truncateAfter(int64_t t, Output& out) {
  if (heldValid_ && held_.end > t) {
    held_.end = held_.start > t ? held_.start : t;
    if (held_.end <= held_.start) heldValid_ = false;     // ไม่เคยส่ง ทิ้งได้
    else held_.act = finalAct(baseAct(held_.act), held_.start, held_.end);
  }
  for (uint8_t i = 0; i < histLen_; i++) {
    Event& e = hist_[i];
    if (e.end <= t) continue;
    Event r = e;
    r.prevEnd = e.end;
    r.end = e.start > t ? e.start : t;
    r.rev = e.rev + 1;
    e = r;                                                   // ฉบับล่าสุดอยู่ใน hist
    if (out.nEvents < Output::MAX_EVENTS) out.events[out.nEvents++] = r;
  }
}

void Decider::switchTo(int64_t now, Act next, uint8_t tags, Output& out) {
  out.activityChanged = true;
  int64_t t = now;
  if (next == Act::Sleeping) {                               // ย้อนเวลาเริ่มนอน
    t = quietSince_ > onBedSince_ ? quietSince_ : onBedSince_;
    if (t <= 0 || t > now) t = now;
  }

  // กลับไปกิจกรรมเดิมที่ยัง held อยู่ (A → B สั้น → A) = ต่อ A เดิม ไม่มี B
  const bool shortCur = t - curSince_ < cfg_.minActivityS;
  if (heldValid_ && baseAct(held_.act) == next && (shortCur || t <= curSince_) && held_.end >= t - cfg_.minActivityS) {
    cur_ = next; curSince_ = held_.start; curTags_ = held_.tags | tags;
    heldValid_ = false;
    return;
  }

  int64_t start = t;
  if (t <= curSince_) {
    truncateAfter(t, out);                                   // ปัจจุบันถูกกลืนทั้งช่วง
  } else if (shortCur) {
    start = curSince_;                                       // สั้นกว่า 1 นาที: ยกเวลาให้กิจกรรมใหม่
  } else {
    Event closed;
    closed.no = nextNo_++;
    closed.rev = 1;
    closed.act = finalAct(cur_, curSince_, t);
    closed.tags = curTags_;
    closed.start = curSince_;
    closed.end = t;
    closed.prevEnd = 0;
    if (heldValid_) emit(held_, out);
    held_ = closed;
    heldValid_ = true;
  }
  cur_ = next;
  curTags_ = tags;
  curSince_ = start;
}

bool Decider::alertReady(AlertType t, int64_t now) const {
  int64_t last = lastAlert_[(int)t];
  return last == 0 || now - last >= cfg_.alertCooldownS;
}

void Decider::pushAlert(AlertType t, int64_t now, int64_t dur, Output& out) {
  lastAlert_[(int)t] = now;
  Alert a; a.type = t; a.act = cur_; a.durationS = dur;
  out.alerts[out.nAlerts++] = a;
}

void Decider::checkAlerts(int64_t now, Output& out) {
  if (sitStart_ && now - sitStart_ >= cfg_.sitLimitS && alertReady(AlertType::SittingTooLong, now))
    pushAlert(AlertType::SittingTooLong, now, now - sitStart_, out);

  const bool ent = cur_ == Act::Game || cur_ == Act::Video;   // เกม ↔ วิดีโอ นับต่อเนื่อง
  if (!ent) entStart_ = 0;
  else if (!entStart_) entStart_ = curSince_;
  if (entStart_ && now - entStart_ >= cfg_.entLimitS && alertReady(AlertType::EntertainmentTooLong, now))
    pushAlert(AlertType::EntertainmentTooLong, now, now - entStart_, out);

  const bool darkRead = cur_ == Act::Reading && roomDark(now);
  if (!darkRead) darkReadSince_ = 0;
  else if (!darkReadSince_) darkReadSince_ = now;
  if (darkReadSince_ && now - darkReadSince_ >= cfg_.darkReadS && alertReady(AlertType::TooDarkReading, now))
    pushAlert(AlertType::TooDarkReading, now, now - darkReadSince_, out);
}

void Decider::tick(int64_t now, Output& out) {
  out.nEvents = 0;
  out.nAlerts = 0;
  out.activityChanged = false;
  if (curSince_ == 0) curSince_ = now;

  // held ส่งได้เมื่อกิจกรรมปัจจุบันยาวครบ 1 นาที (ไม่มีทางกลับไปต่อแล้ว)
  if (heldValid_ && now - curSince_ >= cfg_.minActivityS) {
    emit(held_, out);
    heldValid_ = false;
  }

  if (forceEval_ || now - lastEval_ >= cfg_.evalPeriodS) {
    forceEval_ = false;
    lastEval_ = now;
    uint8_t tags = 0;
    Act c = evaluate(now, tags);
    win_[winPos_] = c;
    winTags_[winPos_] = tags;
    winPos_ = (winPos_ + 1) % cfg_.windowSize;
    if (winLen_ < cfg_.windowSize) winLen_++;

    uint8_t same = 0, multi = 0;
    for (uint8_t i = 0; i < winLen_; i++) {
      if (win_[i] != c) continue;
      same++;
      if (winTags_[i] & TAG_MULTITASK) multi++;
    }

    if (c == baseAct(cur_)) {
      if (multi >= 3) curTags_ |= TAG_MULTITASK;             // tag ติดเมื่อเห็น multitask บ่อยพอ
    } else {
      // ลำดับ 1–3 (ผู้ใช้สั่ง) เปลี่ยนทันทีทั้งตอนเข้าและออก · กฎอัตโนมัติต้อง 4 ใน 5
      const bool userDriven = actPriority(c) <= 3 || actPriority(cur_) <= 3;
      if (userDriven || same >= cfg_.windowAgree) switchTo(now, c, tags, out);
    }
  }

  checkAlerts(now, out);
}

}  // namespace daydial
