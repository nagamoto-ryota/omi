#include "charge_status.h"

void charge_status_reset(struct charge_status *s)
{
	s->battery_low = false;
	s->mv_count = 0;
	s->chg_low_since = -1;
	s->chg_high_since = -1;
	s->relow = false;
}

enum charge_state charge_status_update(struct charge_status *s, bool usb, bool chg_low, int mv, int64_t now_ms)
{
	if (!usb)
	{
		charge_status_reset(s);
		return CHARGE_NONE;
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
		if (s->chg_high_since < 0)
		{
			s->chg_high_since = now_ms;
		}
	}
	else if (s->chg_low_since < 0)
	{
		s->chg_low_since = now_ms;
		s->relow = s->chg_high_since >= 0 && now_ms - s->chg_high_since >= CHARGE_CHG_HIGH_MS;
		s->chg_high_since = -1;
	}

	if (s->battery_low)
	{
		return CHARGE_ACTIVE;
	}
	if (!chg_low)
	{
		return CHARGE_NONE;
	}
	int64_t wait_ms = s->relow ? CHARGE_CHG_RELOW_MS : CHARGE_CHG_LOW_MS;
	return now_ms - s->chg_low_since >= wait_ms ? CHARGE_ACTIVE : CHARGE_CHECKING;
}
