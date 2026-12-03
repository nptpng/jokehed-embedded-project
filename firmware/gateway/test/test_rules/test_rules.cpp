// Unit tests ของ rules.* — รันบนคอม ไม่ต้องมีบอร์ด
//   macOS/Linux: pio test -e native
//   Windows:     pio test -e native_win
#include <unity.h>
#include "rules.h"

using namespace daydial;

// เที่ยงคืนเวลาไทยของวันหนึ่ง (UTC+7) · ชั่วโมง h = DAY + h*3600
static const int64_t DAY = 1794762000;
static int64_t at(int h, int m = 0) { return DAY + h * 3600 + m * 60; }

struct Sim {
  Decider r;
  int64_t now;
  Output  out;
  Event   events[64]; int nEvents = 0;
  Alert   alerts[32]; int nAlerts = 0;

  explicit Sim(int64_t start, Config c = Config()) : r(c), now(start) { r.tick(now, out); collect(); }

  void collect() {
    for (int i = 0; i < out.nEvents; i++) events[nEvents++] = out.events[i];
    for (int i = 0; i < out.nAlerts; i++) alerts[nAlerts++] = out.alerts[i];
  }
  // เดินเวลาไปทีละ 1 วิ เรียก feed ทุก 5 วิ
  template <typename F> void run(int64_t seconds, F feed) {
    for (int64_t s = 0; s < seconds; s++) {
      now++;
      if (now % 5 == 0) feed(now);
      r.tick(now, out);
      collect();
    }
  }
  int countAct(Act a, uint16_t rev = 1) const {
    int n = 0;
    for (int i = 0; i < nEvents; i++) if (events[i].act == a && events[i].rev == rev) n++;
    return n;
  }
  const Event* last(Act a) const {
    for (int i = nEvents - 1; i >= 0; i--) if (events[i].act == a) return &events[i];
    return nullptr;
  }
};

// ── ตัวป้อนข้อมูลสำเร็จรูป ──
static void deskWith(Decider& r, int64_t t, uint16_t labels) {
  r.onCam(t, labels);
  r.onDesk(t, true, true);
  r.onBed(t, false, 0, false);
  r.onLight(t, 3000);
}
static void nobody(Decider& r, int64_t t) {
  r.onCam(t, 0);
  r.onDesk(t, true, false);
  r.onBed(t, false, 0, false);
  r.onLight(t, 3000);
}

// ════════════════════ โต๊ะ ════════════════════
void test_reading_needs_4_of_5() {
  Sim s(at(10));
  s.run(14, [&](int64_t t) { deskWith(s.r, t, L_PERSON | L_BOOK); });     // ตัดสินที่ +5, +10 → 2 ผล
  TEST_ASSERT_TRUE(s.r.current() != Act::Reading);
  s.run(5, [&](int64_t t) { deskWith(s.r, t, L_PERSON | L_BOOK); });      // +15 → 3 ผล ยังไม่พอ
  TEST_ASSERT_TRUE(s.r.current() != Act::Reading);
  s.run(5, [&](int64_t t) { deskWith(s.r, t, L_PERSON | L_BOOK); });      // +20 → ผลที่ 4
  TEST_ASSERT_EQUAL((int)Act::Reading, (int)s.r.current());
}

void test_flicker_does_not_switch() {
  Sim s(at(10));
  int i = 0;
  s.run(300, [&](int64_t t) {   // หนังสือ 3 ครั้ง สลับมือถือ 2 ครั้ง วนไป → ไม่ถึง 4/5 ทั้งคู่
    uint16_t L = (i++ % 5 < 3) ? (L_PERSON | L_BOOK) : (L_PERSON | L_PHONE);
    deskWith(s.r, t, L);
  });
  TEST_ASSERT_TRUE(s.r.current() != Act::Phone);
}

void test_multitask_eating_with_video() {
  Sim s(at(12));
  s.run(60, [&](int64_t t) {
    deskWith(s.r, t, L_PERSON | L_BOWL | L_KEYBOARD);
    s.r.onPc(t, PcCat::Video);
  });
  TEST_ASSERT_EQUAL((int)Act::Eating, (int)s.r.current());
  TEST_ASSERT_TRUE(s.r.tags() & TAG_MULTITASK);
  TEST_ASSERT_EQUAL((int)Group::Eating, (int)actGroup(s.r.current()));
}

void test_cup_next_to_keyboard_is_computer() {
  Sim s(at(14));
  s.run(60, [&](int64_t t) {
    deskWith(s.r, t, L_PERSON | L_CUP | L_KEYBOARD);
    s.r.onPc(t, PcCat::Work);
  });
  TEST_ASSERT_EQUAL((int)Act::Work, (int)s.r.current());
}

void test_pc_stale_gives_computer() {
  Sim s(at(14));
  s.r.onPc(s.now, PcCat::Game);                                            // แล้วไม่ส่งอีก
  s.run(60, [&](int64_t t) { deskWith(s.r, t, L_PERSON | L_MOUSE); });
  TEST_ASSERT_EQUAL((int)Act::Computer, (int)s.r.current());
}

void test_short_activity_is_absorbed() {
  Sim s(at(9));
  s.run(300, [&](int64_t t) { deskWith(s.r, t, L_PERSON | L_BOOK); });
  int64_t readingSince = s.r.since();
  s.run(40, [&](int64_t t) { deskWith(s.r, t, L_PERSON | L_PHONE); });    // มือถือสั้นๆ
  s.run(300, [&](int64_t t) { deskWith(s.r, t, L_PERSON | L_BOOK); });
  TEST_ASSERT_EQUAL((int)Act::Reading, (int)s.r.current());
  TEST_ASSERT_EQUAL(readingSince, s.r.since());                             // ต่อช่วงเดิม
  TEST_ASSERT_EQUAL(0, s.countAct(Act::Phone));
}

void test_closed_event_has_real_times() {
  Sim s(at(9));
  s.run(600, [&](int64_t t) { deskWith(s.r, t, L_PERSON | L_BOOK); });
  s.run(600, [&](int64_t t) { nobody(s.r, t); });
  const Event* e = s.last(Act::Reading);
  TEST_ASSERT_NOT_NULL(e);
  TEST_ASSERT_TRUE(e->end - e->start >= 540);
  TEST_ASSERT_EQUAL((int)Act::Away, (int)s.r.current());
  TEST_ASSERT_EQUAL(e->end, s.r.since());                                   // ช่วงไม่ทับ ไม่มีรู
}

// ════════════════════ เตียง ════════════════════
static void bed(Decider& r, int64_t t, uint32_t vib, int light = 3000) {
  r.onBed(t, true, vib, false);
  r.onDesk(t, true, false);
  r.onCam(t, 0);
  r.onLight(t, light);
}

void test_sleep_backdates_to_last_motion() {
  Sim s(at(22));
  s.run(600, [&](int64_t t) { bed(s.r, t, 3); });                           // ขยับ 10 นาที
  TEST_ASSERT_EQUAL((int)Act::BedRest, (int)s.r.current());
  int64_t lastMotion = s.now - (s.now % 5);
  s.run(1300, [&](int64_t t) { bed(s.r, t, 0); });                          // นิ่ง > 20 นาที
  TEST_ASSERT_EQUAL((int)Act::Sleeping, (int)s.r.current());
  TEST_ASSERT_INT64_WITHIN(5, lastMotion, s.r.since());                     // ย้อนเวลาเริ่ม
  s.run(120, [&](int64_t t) { bed(s.r, t, 0); });                           // ให้ held ถูกส่ง
  const Event* e = s.last(Act::BedRest);
  TEST_ASSERT_NOT_NULL(e);
  TEST_ASSERT_EQUAL(s.r.since(), e->end);                                   // bed_rest จบตอนเริ่มนอน
}

void test_dark_room_sleeps_after_5_min() {
  Sim s(at(23));
  s.run(60, [&](int64_t t) { bed(s.r, t, 2, 400); });
  s.run(360, [&](int64_t t) { bed(s.r, t, 0, 400); });                      // มืด นิ่ง 6 นาที
  TEST_ASSERT_EQUAL((int)Act::Sleeping, (int)s.r.current());
}

void test_daytime_short_sleep_is_nap() {
  Sim s(at(13));
  s.run(1500, [&](int64_t t) { bed(s.r, t, 0); });                          // หลับ ~13:00
  TEST_ASSERT_EQUAL((int)Act::Sleeping, (int)s.r.current());
  s.run(1800, [&](int64_t t) { bed(s.r, t, 0); });
  s.run(300, [&](int64_t t) { nobody(s.r, t); });
  TEST_ASSERT_EQUAL(1, s.countAct(Act::Nap));
  TEST_ASSERT_EQUAL(0, s.countAct(Act::Sleeping));
}

void test_night_sleep_is_not_nap() {
  Sim s(at(23));
  s.run(1500, [&](int64_t t) { bed(s.r, t, 0); });
  s.run(1800, [&](int64_t t) { bed(s.r, t, 0); });
  s.run(300, [&](int64_t t) { nobody(s.r, t); });
  TEST_ASSERT_EQUAL(1, s.countAct(Act::Sleeping));
}

void test_bed_works_when_laptop_off() {
  Sim s(at(22));
  s.run(1500, [&](int64_t t) {                                              // ไม่มี cam / pc เลย
    s.r.onBed(t, true, 0, false);
    s.r.onDesk(t, true, false);
  });
  TEST_ASSERT_EQUAL((int)Act::Sleeping, (int)s.r.current());
}

void test_backdate_revises_published_event() {
  Config c;
  c.sleepQuietS = 600;
  Sim s(at(21), c);
  s.run(600, [&](int64_t t) { deskWith(s.r, t, L_PERSON | L_BOOK); });     // reading
  // ขึ้นเตียงนิ่งๆ แต่ IR อ่านไม่ติด 3 นาทีแรกระหว่างรอ → กล้องเห็นโต๊ะว่าง (away ถูกส่งไปแล้ว)
  int64_t bedFrom = s.now;
  s.run(200, [&](int64_t t) { nobody(s.r, t); });
  s.run(200, [&](int64_t t) { bed(s.r, t, 0); });
  (void)bedFrom;
  s.run(700, [&](int64_t t) { bed(s.r, t, 0); });
  TEST_ASSERT_EQUAL((int)Act::Sleeping, (int)s.r.current());
  TEST_ASSERT_EQUAL(1, s.countAct(Act::Away, 2));                           // away ที่ส่งไปแล้วถูกแก้เป็น rev 2
  // event ทุกอันที่ส่งต้องจบไม่เกินเวลาเริ่มนอน (ฉบับล่าสุดของแต่ละ event)
  for (int i = 0; i < s.nEvents; i++) {
    const Event& e = s.events[i];
    bool newer = false;
    for (int j = i + 1; j < s.nEvents; j++) if (s.events[j].no == e.no) newer = true;
    if (!newer) TEST_ASSERT_TRUE(e.end <= s.r.since());
  }
}

// ════════════════════ ผู้ใช้สั่ง ════════════════════
void test_private_wins_immediately() {
  Sim s(at(22));
  s.run(1500, [&](int64_t t) { bed(s.r, t, 0); });
  TEST_ASSERT_EQUAL((int)Act::Sleeping, (int)s.r.current());
  s.r.setPrivate(true);
  s.run(1, [&](int64_t t) { bed(s.r, t, 0); });
  TEST_ASSERT_EQUAL((int)Act::Private, (int)s.r.current());
  TEST_ASSERT_EQUAL((int)Group::Other, (int)actGroup(Act::Private));
  s.run(300, [&](int64_t t) { bed(s.r, t, 0); });
  s.r.setPrivate(false);
  s.run(1, [&](int64_t t) { bed(s.r, t, 0); });
  TEST_ASSERT_EQUAL((int)Act::Sleeping, (int)s.r.current());
}

void test_shower_button() {
  Sim s(at(7));
  s.run(120, [&](int64_t t) { nobody(s.r, t); });
  s.r.onBed(s.now, false, 0, true);
  s.run(1, [&](int64_t t) { s.r.onBed(t, false, 0, true); });
  TEST_ASSERT_EQUAL((int)Act::Shower, (int)s.r.current());
  s.run(600, [&](int64_t t) { s.r.onBed(t, false, 0, true); s.r.onDesk(t, true, false); });
  s.r.onBed(s.now, false, 0, false);
  s.run(1, [&](int64_t t) { nobody(s.r, t); });
  TEST_ASSERT_TRUE(s.r.current() != Act::Shower);
  s.run(120, [&](int64_t t) { nobody(s.r, t); });
  TEST_ASSERT_EQUAL(1, s.countAct(Act::Shower));
}

void test_manual_gym() {
  Sim s(at(17));
  s.r.setManual(Act::Gym, true);
  s.run(1, [&](int64_t t) { nobody(s.r, t); });
  TEST_ASSERT_EQUAL((int)Act::Gym, (int)s.r.current());
  TEST_ASSERT_EQUAL((int)Group::Outside, (int)actGroup(Act::Gym));
  s.r.setManual(Act::Gym, false);
  s.run(1, [&](int64_t t) { nobody(s.r, t); });
  TEST_ASSERT_TRUE(s.r.current() != Act::Gym);
}

// ════════════════════ outside ════════════════════
void test_outside_after_phone_missing() {
  Sim s(at(15));
  s.run(60, [&](int64_t t) { nobody(s.r, t); s.r.onPhone(t, true, 300); });
  TEST_ASSERT_EQUAL((int)Act::Away, (int)s.r.current());
  s.run(60, [&](int64_t t) { nobody(s.r, t); s.r.onPhone(t, true, 700); });
  TEST_ASSERT_EQUAL((int)Act::Outside, (int)s.r.current());
}

void test_stale_phone_is_not_outside() {
  Sim s(at(15));
  s.r.onPhone(s.now, true, 900);                                            // แล้ว watcher ดับ
  s.run(300, [&](int64_t t) { nobody(s.r, t); });
  TEST_ASSERT_EQUAL((int)Act::Away, (int)s.r.current());
}

// ════════════════════ alerts ════════════════════
void test_sitting_alert_once_per_30_min() {
  Sim s(at(9));
  s.run(3600 + 1800 + 30, [&](int64_t t) { deskWith(s.r, t, L_PERSON | L_KEYBOARD); });
  int n = 0;
  for (int i = 0; i < s.nAlerts; i++) if (s.alerts[i].type == AlertType::SittingTooLong) n++;
  TEST_ASSERT_EQUAL(2, n);                                                  // 60 นาที และ 90 นาที
}

void test_entertainment_alert() {
  Sim s(at(20));
  s.run(5500, [&](int64_t t) {
    deskWith(s.r, t, L_PERSON | L_KEYBOARD);
    s.r.onPc(t, (t / 600) % 2 ? PcCat::Game : PcCat::Video);              // สลับเกม/วิดีโอ นับต่อ
  });
  int n = 0;
  for (int i = 0; i < s.nAlerts; i++) if (s.alerts[i].type == AlertType::EntertainmentTooLong) n++;
  TEST_ASSERT_EQUAL(1, n);
}

void test_dark_reading_alert() {
  Sim s(at(20));
  s.run(120, [&](int64_t t) { deskWith(s.r, t, L_PERSON | L_BOOK); s.r.onLight(t, 500); });
  TEST_ASSERT_EQUAL(1, s.nAlerts);
  TEST_ASSERT_EQUAL((int)AlertType::TooDarkReading, (int)s.alerts[0].type);
}

void test_restore_after_reboot() {
  Decider r;
  r.restore(Act::Sleeping, at(1), 42);
  TEST_ASSERT_EQUAL((int)Act::Sleeping, (int)r.current());
  TEST_ASSERT_EQUAL(at(1), r.since());
  TEST_ASSERT_EQUAL(42u, r.nextEventNo());
  Decider p;
  p.restore(Act::Private, at(1), 1);
  TEST_ASSERT_EQUAL((int)Act::Unknown, (int)p.current());                  // private ไม่ถูกจำ
}

void test_names() {
  TEST_ASSERT_EQUAL_STRING("bed_rest", actName(Act::BedRest));
  TEST_ASSERT_EQUAL_STRING("class", actName(Act::ClassManual));
  TEST_ASSERT_EQUAL(L_PHONE, labelBit("cell phone"));
  TEST_ASSERT_EQUAL((int)PcCat::Video, (int)pcCatFromString("video"));
  TEST_ASSERT_EQUAL(165, groupAngle(Group::Other));
}

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_reading_needs_4_of_5);
  RUN_TEST(test_flicker_does_not_switch);
  RUN_TEST(test_multitask_eating_with_video);
  RUN_TEST(test_cup_next_to_keyboard_is_computer);
  RUN_TEST(test_pc_stale_gives_computer);
  RUN_TEST(test_short_activity_is_absorbed);
  RUN_TEST(test_closed_event_has_real_times);
  RUN_TEST(test_sleep_backdates_to_last_motion);
  RUN_TEST(test_dark_room_sleeps_after_5_min);
  RUN_TEST(test_daytime_short_sleep_is_nap);
  RUN_TEST(test_night_sleep_is_not_nap);
  RUN_TEST(test_bed_works_when_laptop_off);
  RUN_TEST(test_backdate_revises_published_event);
  RUN_TEST(test_private_wins_immediately);
  RUN_TEST(test_shower_button);
  RUN_TEST(test_manual_gym);
  RUN_TEST(test_outside_after_phone_missing);
  RUN_TEST(test_stale_phone_is_not_outside);
  RUN_TEST(test_sitting_alert_once_per_30_min);
  RUN_TEST(test_entertainment_alert);
  RUN_TEST(test_dark_reading_alert);
  RUN_TEST(test_restore_after_reboot);
  RUN_TEST(test_names);
  return UNITY_END();
}
