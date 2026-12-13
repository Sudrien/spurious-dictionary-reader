/*
 * batttext.c -- see batttext.h. Errant Moving Map's (its 0060, 0062),
 * copied in 0042; Spurious's i18n.h has no translator type, so it is
 * here.
 *
 * SPDX-License-Identifier: MIT
 */
#include "batttext.h"

#include <stdio.h>

#include "i18n.h"           /* N_() only; the table is the caller's */
#define I18N_TR(tr, s)  ((tr) ? (tr)(s) : (s))

batttext_kind_t batttext(int pct, bool charging, bool external, char *out, size_t n)
{
    return batttext_tr(pct, charging, external, NULL, out, n);
}

batttext_kind_t batttext_tr(int pct, bool charging, bool external, const char *(*tr)(const char *),
                            char *out, size_t n)
{
    if (external) { snprintf(out, n, "%s", I18N_TR(tr, N_("NO BATT"))); return BATTTEXT_NONE; }
    if (pct < 0)  { snprintf(out, n, "%s", I18N_TR(tr, N_("BATT"))); return BATTTEXT_PLAIN; }
    /* Defeatist's 6012: full first, so never "CHRG 100%" */
    if (pct >= 100) { snprintf(out, n, "%s", I18N_TR(tr, N_("CHARGED"))); return BATTTEXT_CHARGE; }
    if (charging) { snprintf(out, n, I18N_TR(tr, N_("CHRG %d%%")), pct); return BATTTEXT_CHARGE; }
    snprintf(out, n, I18N_TR(tr, N_("BATT %d%%")), pct);
    return pct <= BATTTEXT_LOW_PCT ? BATTTEXT_LOW : BATTTEXT_PLAIN;
}
