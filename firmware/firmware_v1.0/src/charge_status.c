#include "charge_status.h"

void charge_status_reset(struct charge_status *s)
{
	s->battery_low = false;
	s->mv_count = 0;
	s->chg_low_since = -1;
}

bool charge_status_update(struct charge_status *s, bool usb, bool chg_low, int mv, int64_t now_ms)
{
	if (!usb)
	{
		charge_status_reset(s);
		return false;
	}

	bool toward_change = mv >= 0 && (s->battery_low ? mv >= CHARGE_MV_HIGH : mv < CHARGE_MV_LOW);
	s->mv_count = toward_change ? s->mv_count + 1 : 0;
	if (s->mv_count >= CHARGE_MV_COUNT)
	{
		s->battery_low = !s->battery_low;
		s->mv_count = 0;
	}

	if (!chg_low)
	{
		s->chg_low_since = -1;
	}
	else if (s->chg_low_since < 0)
	{
		s->chg_low_since = now_ms;
	}

	return s->battery_low || (s->chg_low_since >= 0 && now_ms - s->chg_low_since >= CHARGE_CHG_LOW_MS);
}
