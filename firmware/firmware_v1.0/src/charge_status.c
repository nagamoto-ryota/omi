#include "charge_status.h"

void charge_status_reset(struct charge_status *s)
{
	*s = (struct charge_status){
		.chg_low_since = -1,
		.chg_high_since = -1,
		.chg_wait_ms = CHARGE_CHG_LOW_MS,
	};
}

static int min_int(int a, int b)
{
	return a < b ? a : b;
}

static int max_int(int a, int b)
{
	return a > b ? a : b;
}

static void update_battery_low(struct charge_status *s, int mv)
{
	bool toward_change = mv >= 0 && (s->battery_low ? mv >= CHARGE_MV_HIGH : mv < CHARGE_MV_LOW);
	s->mv_count = toward_change ? s->mv_count + 1 : 0;
	if (s->mv_count >= CHARGE_MV_COUNT)
	{
		s->battery_low = !s->battery_low;
		s->mv_count = 0;
	}
}

static void update_drop(struct charge_status *s, int mv)
{
	if (mv < 0)
	{
		s->history_count = 0;
		return;
	}
	for (int i = CHARGE_HISTORY - 1; i > 0; i--)
	{
		s->history[i] = s->history[i - 1];
	}
	s->history[0] = mv;
	if (s->history_count < CHARGE_HISTORY)
	{
		s->history_count++;
	}

	if (s->drop_below > 0)
	{
		s->drop_end_count = mv >= s->drop_below ? s->drop_end_count + 1 : 0;
		if (s->drop_end_count >= CHARGE_MV_COUNT)
		{
			s->drop_below = 0;
		}
		return;
	}
	if (s->history_count < CHARGE_HISTORY)
	{
		return;
	}
	int before = min_int(s->history[3], s->history[4]);
	int after = max_int(max_int(s->history[0], s->history[1]), s->history[2]);
	if (before - after >= CHARGE_DROP_MV)
	{
		s->drop_below = before - CHARGE_DROP_MV / 2;
		s->drop_end_count = 0;
		s->connected = true;
	}
}

static void update_chg(struct charge_status *s, bool chg_low, int64_t now_ms)
{
	if (!chg_low)
	{
		s->chg_low_since = -1;
		if (s->chg_high_since < 0)
		{
			s->chg_high_since = now_ms;
		}
		// 電池が外れた（スイッチ OFF）かもしれないので、古い「つながっている」は捨てる
		if (s->drop_below == 0 && now_ms - s->chg_high_since >= CHARGE_CHG_HIGH_MS)
		{
			s->connected = false;
		}
		return;
	}
	if (s->chg_low_since < 0)
	{
		bool relow = s->chg_high_since >= 0 && now_ms - s->chg_high_since >= CHARGE_CHG_HIGH_MS;
		s->chg_wait_ms = relow ? CHARGE_CHG_RELOW_MS : CHARGE_CHG_LOW_MS;
		s->chg_low_since = now_ms;
		s->chg_high_since = -1;
	}
	if (s->connected)
	{
		s->chg_wait_ms = CHARGE_CHG_CONNECTED_MS;
		s->connected = false;
	}
}

enum charge_state charge_status_update(struct charge_status *s, bool usb, bool chg_low, int mv, int64_t now_ms)
{
	if (!usb)
	{
		charge_status_reset(s);
		s->connected = true; // USB なしで動いている = 電池で動いている
		return CHARGE_NONE;
	}

	update_battery_low(s, mv);
	update_drop(s, mv);
	update_chg(s, chg_low, now_ms);

	if (s->battery_low || s->drop_below > 0)
	{
		return CHARGE_ACTIVE;
	}
	if (!chg_low)
	{
		return CHARGE_NONE;
	}
	return now_ms - s->chg_low_since >= s->chg_wait_ms ? CHARGE_ACTIVE : CHARGE_CHECKING;
}

bool boot_battery_empty(uint8_t *count, int mv)
{
	*count = mv >= 0 && mv < BOOT_EMPTY_MV ? *count + 1 : 0;
	return *count >= BOOT_EMPTY_COUNT;
}
