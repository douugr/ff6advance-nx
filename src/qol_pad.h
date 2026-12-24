#ifndef QOL_PAD_H
#define QOL_PAD_H
/* Pad chords shared by the QoL toggles. Bits are 1 << SDL_CONTROLLER_BUTTON_*,
 * which is also the order of the host's kGamepadBtn_* mask.
 *
 * A chord fires when it is let go, and only if none of the other "system"
 * buttons joined in: R3 alone, L3+R3 and Select+R3 are three different things,
 * and at the moment R3 goes down nobody can tell which one is coming. */
#include "host_main.h"

typedef struct QolPadChord { unsigned mask; unsigned seen; } QolPadChord;

static inline int QolPadChordFired(QolPadChord *ch)
{
  /* Back, Guide, L3, R3 */
  const unsigned system = (1u << 4) | (1u << 5) | (1u << 7) | (1u << 8);
  const unsigned held = snesrecomp_desktop_pad_held() & (system | ch->mask);
  if (!ch->mask) return 0;
  if (held) { ch->seen |= held; return 0; }
  const int fired = ch->seen == ch->mask;
  ch->seen = 0;
  return fired;
}
#endif
