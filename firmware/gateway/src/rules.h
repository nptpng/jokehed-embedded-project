// ============================================================
//  firmware/gateway/src/rules.h — DayDial activity rules (Pornpipat)
//
//  C++ ล้วน ไม่พึ่ง Arduino → ทดสอบบนคอมได้ (pio test -e native / native_win)
//  เวลาทั้งหมดเป็น Unix วินาที ผู้เรียกต้องส่งเวลาที่ถูกต้อง (หลัง NTP) เท่านั้น
//
//  วิธีใช้ (ใน netTask ของ gw1):
//    Decider rules;                 // ครั้งเดียว
//    rules.onBed(...) / onCam(...) / onPc(...) / onPhone(...)   ← ตอนข้อความเข้า
//    rules.onDesk(...) / onLight(...)                           ← ทุก ~1 วิ
//    rules.setPrivate(on) / setManual(Act::Gym, on)             ← ปุ่ม / bot
//    Output out; rules.tick(now, out);                          ← ทุก ~1 วิ
//      out.events[] → publish event + last_event · out.alerts[] → daydial/gw/alert
//      out.activityChanged → ขยับเข็ม + ส่ง state Shadow
//
//  ต้นฉบับกฎ: README ของ repo + docs/message-format.md ข้อ 5, 5.1 · รายละเอียดการออกแบบ: docs/rules.md
// ============================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace daydial {

// ── กลุ่มบนหน้าปัด 6 กลุ่ม (ลำดับนี้ = ลำดับมุม 15/45/75/105/135/165°) ──
enum class Group : uint8_t { Sleep, Study, Entertainment, Eating, Outside, Other, Count };

// ── กิจกรรม (ค่าตัวเลขใช้เป็น act_code ใน Feed ห้ามสลับลำดับ เพิ่มได้แค่ท้าย) ──
enum class Act : uint8_t {
  Unknown = 0,   // หลักฐานไม่พอ / ข้อมูลหมดอายุ
  Private,       // ปุ่ม privacy หรือ /private
  Gym,           // /gym (manual)
  ClassManual,   // /class (manual) — ชื่อ "class" เหมือน ClassPc
  Shower,        // ปุ่มอาบน้ำ bed1 (shower_on)
  Sleeping,      // IR บนเตียง + นิ่ง 20 นาที (5 นาทีถ้ามืด) ย้อนเวลาเริ่ม
  Nap,           // Sleeping ที่เริ่มกลางวันและสั้นกว่า 90 นาที (ตัดสินตอนปิด event)
  BedRest,       // IR บนเตียง + มีการขยับ
  Eating,
  Reading,
  Game, Video, ClassPc, Work, Social,   // คอม + category จาก pc1
  Computer,      // คอมแต่ไม่รู้ category (pc1 ไม่สด หรือ other)
  Phone,         // มือถือที่โต๊ะ
  Desk,          // มีคนที่โต๊ะแต่ไม่เข้ากฎไหน
  Outside,       // มือถือหายจาก Wi-Fi > 10 นาที และไม่มีคนที่โต๊ะ/เตียง
  Away,          // ไม่มีคนที่โต๊ะ/เตียง แต่ยังไม่ถึงเกณฑ์ outside
  Count
};

const char* actName(Act a);
Group       actGroup(Act a);
const char* groupName(Group g);
int         groupAngle(Group g);
uint8_t     actPriority(Act a);     // 1 = สูงสุด (ข้อ 5.1)

// ── labels จาก YOLO (bit mask) ──
enum : uint16_t {
  L_PERSON = 1u << 0, L_BOOK = 1u << 1, L_KEYBOARD = 1u << 2, L_MOUSE = 1u << 3,
  L_LAPTOP = 1u << 4, L_PHONE = 1u << 5, L_CUP = 1u << 6, L_BOWL = 1u << 7,
};
uint16_t labelBit(const char* cls);   // "cell phone" → L_PHONE, ไม่รู้จัก → 0

enum class PcCat : uint8_t { None, Game, Video, Class, Work, Social, Other };
PcCat pcCatFromString(const char* s);

enum : uint8_t { TAG_MULTITASK = 1u << 0 };

struct Config {
  int64_t freshS          = 15;     // sample รอบ 5 วิ หมดอายุหลัง 15 วิ (ข้อ 5.1)
  int64_t phoneStaleS     = 120;    // ผล ping มือถือหมดอายุ
  int64_t outsideMissingS = 600;    // มือถือหาย > 10 นาที = outside
  int64_t evalPeriodS     = 5;      // ผลหนึ่งครั้งต่อ 5 วิ (ตรงกับรอบกล้อง)
  uint8_t windowSize      = 5;      // anti-flicker: 4 ใน 5
  uint8_t windowAgree     = 4;
  int64_t minActivityS    = 60;     // กิจกรรมสั้นกว่า 1 นาทีไม่นับ
  int64_t sleepQuietS     = 1200;   // นิ่ง 20 นาที = หลับ
  int64_t sleepQuietDarkS = 300;    // ห้องมืด: 5 นาที
  int     ldrDarkMax      = 1500;   // LDR ดิบ ≤ ค่านี้ = มืด (Phonlaphat calibrate)
  int     tzOffsetS       = 7 * 3600;
  int     napFromHour     = 9;      // nap = เริ่มนอน 09:00–17:59 และสั้นกว่า 90 นาที
  int     napToHour       = 18;
  int64_t napMaxS         = 5400;
  int64_t sitLimitS       = 3600;   // alert: นั่งต่อเนื่อง 60 นาที
  int64_t sitLeaveS       = 60;     // ไม่เห็นคน 60 วิ = ยืนยันว่าลุก นับใหม่
  int64_t entLimitS       = 5400;   // alert: เกม/วิดีโอต่อเนื่อง 90 นาที
  int64_t darkReadS       = 30;     // alert: อ่านในที่มืดต่อเนื่อง 30 วิ
  int64_t alertCooldownS  = 1800;   // แต่ละชนิดเตือนได้ครั้งเดียวต่อ 30 นาที
};

// event ที่ปิดแล้ว (rev 1) หรือฉบับแก้ (rev > 1 จากการย้อนเวลานอน)
struct Event {
  uint32_t no;        // เลข event ภายใน boot นี้ → event_id = gw1-<boot_id>-<no>
  uint16_t rev;
  Act      act;
  uint8_t  tags;
  int64_t  start;
  int64_t  end;
  int64_t  prevEnd;   // rev > 1: end เดิมก่อนแก้ (ใช้ลบยอด today_min ส่วนเกิน) · rev 1 = 0
};

enum class AlertType : uint8_t { SittingTooLong, EntertainmentTooLong, TooDarkReading, Count };
const char* alertName(AlertType t);
struct Alert { AlertType type; Act act; int64_t durationS; };

struct Output {
  static const uint8_t MAX_EVENTS = 12;
  Event   events[MAX_EVENTS];
  uint8_t nEvents;
  Alert   alerts[(int)AlertType::Count];
  uint8_t nAlerts;
  bool    activityChanged;
};

class Decider {
 public:
  explicit Decider(const Config& cfg = Config());

  // บูตใหม่: คืนกิจกรรมก่อนไฟดับ (บูตใหม่ private/manual = ปิดเสมอ)
  void restore(Act act, int64_t since, uint32_t nextEventNo);

  void onBed(int64_t ts, bool onBed, uint32_t vib, bool showerOn);
  void onCam(int64_t ts, uint16_t labels);
  void onPc(int64_t ts, PcCat cat);
  void onPhone(int64_t checkedTs, bool valid, int64_t missingS);
  void onDesk(int64_t ts, bool valid, bool present);
  void onLight(int64_t ts, int raw);
  void setPrivate(bool on);
  void setManual(Act act, bool on);   // Act::Gym หรือ Act::ClassManual

  void tick(int64_t now, Output& out);

  Act      current() const { return cur_; }
  uint8_t  tags() const { return curTags_; }
  int64_t  since() const { return curSince_; }
  uint32_t nextEventNo() const { return nextNo_; }
  bool     privateOn() const { return private_; }
  Act      manual() const { return manual_; }
  // event ที่ปิดแล้วแต่ยังรอ 1 นาทีเผื่อกิจกรรมถัดไปสั้นแล้วกลับมาที่เดิม
  bool     held(Event& e) const { if (heldValid_) e = held_; return heldValid_; }
  bool     roomDark(int64_t now) const;

  Act evaluate(int64_t now, uint8_t& tags) const;   // public เพื่อเทสต์

 private:
  bool fresh(bool seen, int64_t ts, int64_t now) const;
  void switchTo(int64_t now, Act next, uint8_t tags, Output& out);
  void emit(const Event& e, Output& out);
  void truncateAfter(int64_t t, Output& out);
  Act  finalAct(Act a, int64_t start, int64_t end) const;
  void checkAlerts(int64_t now, Output& out);
  bool alertReady(AlertType t, int64_t now) const;
  void pushAlert(AlertType t, int64_t now, int64_t dur, Output& out);

  Config cfg_;

  // ข้อมูลล่าสุดจากแต่ละแหล่ง
  bool    bedSeen_ = false, onBed_ = false, showerOn_ = false;
  int64_t bedTs_ = 0, onBedSince_ = 0, quietSince_ = 0;
  bool    camSeen_ = false;  uint16_t labels_ = 0;  int64_t camTs_ = 0;
  bool    pcSeen_ = false;   PcCat pcCat_ = PcCat::None;  int64_t pcTs_ = 0;
  bool    phoneValid_ = false; int64_t phoneTs_ = 0, phoneMissingS_ = 0;
  bool    deskSeen_ = false, deskValid_ = false, deskPresent_ = false;  int64_t deskTs_ = 0;
  bool    lightSeen_ = false; int lightRaw_ = 4095; int64_t lightTs_ = 0;
  bool    private_ = false;  Act manual_ = Act::Unknown;
  bool    forceEval_ = true;

  // anti-flicker
  Act     win_[8];
  uint8_t winTags_[8];
  uint8_t winLen_ = 0, winPos_ = 0;
  int64_t lastEval_ = 0;

  // กิจกรรมปัจจุบัน
  Act     cur_ = Act::Unknown;
  uint8_t curTags_ = 0;
  int64_t curSince_ = 0;
  uint32_t nextNo_ = 1;

  bool    heldValid_ = false;
  Event   held_;
  static const uint8_t HIST = 8;    // event ที่ส่งแล้ว เก็บไว้แก้ย้อนหลัง
  Event   hist_[HIST];
  uint8_t histLen_ = 0, histPos_ = 0;

  // alerts
  int64_t lastAlert_[(int)AlertType::Count];
  int64_t sitStart_ = 0, sitAbsentSince_ = 0;
  int64_t entStart_ = 0, darkReadSince_ = 0;
};

}  // namespace daydial
