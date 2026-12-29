#pragma once
// Non-blocking load protection state machine (hardware independent)
struct Chan {
  bool on = true;
  const char* why = "";
  unsigned long since = 0, high = 0, low = 0;
  Chan() = default;
  Chan(bool on_, const char* why_, unsigned long since_, unsigned long high_, unsigned long low_)
      : on(on_), why(why_), since(since_), high(high_), low(low_) {}
};
inline void set(Chan& c, bool on, const char* why, unsigned long now) { c = Chan{on, why, now, 0, 0}; }
inline bool held(bool cond, unsigned long& t, unsigned long ms, unsigned long now) {
  if (!cond) { t = 0; return false; }
  if (!t) t = now;
  return now - t >= ms;
}
inline void step(Chan& c, float w, unsigned long now) {
  if (!c.on || now - c.since < 3000) return;
  if (held(w > 4.0f, c.high, 1000, now)) set(c, false, "over", now);
  else if (held(w < 0.3f, c.low, 5000, now)) set(c, false, "under", now);
}
