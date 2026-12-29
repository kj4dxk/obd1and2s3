#pragma once
#include <stdint.h>

// Feed alternating RMT runs at 1 us/tick. A data byte is a zero + 8 bits MSB first.
// Returns 0..255 for a byte, SYNC for a new group, BAD on a broken frame.
struct Aldl160 {
  enum { NONE=-1, SYNC=-2, BAD=-3 };
  unsigned width=0, ones=0, bits=0, value=0;
  bool locked=false, first=false;
  void reset() { *this=Aldl160{}; }
  int reject() { bool report=locked; reset(); return report ? BAD : NONE; }
  int run(bool high, unsigned us) {
    if (!us) return NONE;
    if (!high) {
      if (width && (width+us < 5000 || width+us > 7500)) return reject();
      width=0;
      return NONE;
    }
    if (width || us<150 || us>6150 || (us>1500 && us<2300)) return reject();
    width=us;
    const bool one=us>=2300;
    if (!locked) {
      ones=one ? ones+1 : 0;
      if (ones!=9) return NONE;
      locked=first=true;
      return SYNC;
    }
    if (!bits) {
      if (one) {
        if (first) return NONE; // extra leading sync ones
        locked=false; ones=1; // candidate next sync
        return NONE;
      }
      first=false; bits=1; value=0;
      return NONE;
    }
    value=(value<<1)|one;
    if (++bits!=9) return NONE;
    bits=0;
    return value;
  }
};
