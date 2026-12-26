// charge_status.c の PC 用テスト。
// gcc -Wall -Wextra -Werror -I src tools/test_charge_status.c src/charge_status.c -o /tmp/t && /tmp/t
#include <stdio.h>
#include "charge_status.h"

static struct charge_status s;
static int64_t now;
static int failures;

// 同じ入力を seconds 秒続けた後の判定
static enum charge_state run(int seconds, bool usb, bool chg_low, int mv)
{
	enum charge_state state = CHARGE_NONE;
	for (int i = 0; i < seconds; i++)
	{
		now += 1000;
		state = charge_status_update(&s, usb, chg_low, mv, now);
	}
	return state;
}

static void check(const char *name, enum charge_state got, enum charge_state want)
{
	printf("%s  %s\n", got == want ? "OK" : "NG", name);
	failures += got != want;
}

static void start(void)
{
	charge_status_reset(&s);
	now = 0;
}

int main(void)
{
	start();
	check("ON・減った電池: 3 秒で充電中", run(3, true, true, 3700), CHARGE_ACTIVE);
	check("USB を抜くとすぐ充電中でなくなる", run(1, false, false, 3700), CHARGE_NONE);
	check("USB なしなら CHG が Low でも充電中でない", run(120, false, true, 3700), CHARGE_NONE);

	start();
	check("OFF で挿した直後（CHG が Low）は確認中", run(1, true, true, 4150), CHARGE_CHECKING);
	check("OFF: CHG が Low でも 1 分までは充電中にしない", run(50, true, true, 4150), CHARGE_CHECKING);
	check("OFF のまま CHG が High になれば充電していない", run(600, true, false, 4150), CHARGE_NONE);
	check("続けて ON（CHG は High のまま・減った電池）: 電圧で分かる", run(3, true, false, 3700), CHARGE_ACTIVE);
	check("充電中に OFF にすると 3 秒で充電していない", run(3, true, false, 4150), CHARGE_NONE);
	run(5, true, false, 4150);
	check("続けて ON（ほぼ満充電で電圧の下がりが小さい）: すぐ確認中", run(1, true, true, 4130), CHARGE_CHECKING);
	check("9 秒後もまだ確認中", run(9, true, true, 4130), CHARGE_CHECKING);
	check("10 秒で充電中", run(1, true, true, 4130), CHARGE_ACTIVE);

	start();
	check("USB で起動（残りの多い電池）: 1 分までは確認中", run(60, true, true, 4100), CHARGE_CHECKING);
	check("1 分続けば充電中", run(1, true, true, 4100), CHARGE_ACTIVE);
	check("CHG が High になれば（満充電）充電していない", run(1, true, false, 4150), CHARGE_NONE);
	bool flicker = false;
	for (int i = 0; i < 100; i++)
	{
		flicker |= run(8, true, i % 2 == 0, 4150) == CHARGE_ACTIVE;
	}
	check("CHG が 8 秒ごとに行き来しても充電中にしない", flicker ? CHARGE_ACTIVE : CHARGE_NONE, CHARGE_NONE);
	start();
	run(2, true, false, 4150);
	check("挿した直後の一瞬の High では待ち時間を縮めない", run(30, true, true, 4150), CHARGE_CHECKING);

	start();
	run(10, false, false, -1);
	check("電池で録音中に挿した直後は確認中", run(1, true, true, 4100), CHARGE_CHECKING);
	check("電池で録音中に挿すと 3 秒で充電中", run(3, true, true, 4100), CHARGE_ACTIVE);
	check("そのまま OFF にして CHG が High になれば充電していない", run(2, true, false, 4150), CHARGE_NONE);
	check("その後の Low には 3 秒を使わない", run(8, true, true, 4150), CHARGE_CHECKING);
	run(1, false, false, -1);
	run(2, true, false, 4100);
	check("挿した直後に一瞬 High でも 3 秒で充電中", run(4, true, true, 4100), CHARGE_ACTIVE);

	start();
	run(5, true, true, 4150);
	check("OFF → 挿す → 5 秒後に ON（残りの多い電池）: 3 秒で充電中", run(3, true, true, 4080), CHARGE_ACTIVE);
	check("電圧が上がって満充電に近づいても充電中のまま", run(60, true, true, 4150), CHARGE_ACTIVE);
	check("満充電で CHG が High になれば充電していない", run(1, true, false, 4150), CHARGE_NONE);
	enum charge_state relaxed = CHARGE_NONE;
	for (int mv = 4150; mv >= 4060; mv--)
	{
		relaxed |= run(10, true, false, mv);
	}
	check("満充電の後にゆっくり下がっても充電中にしない", relaxed, CHARGE_NONE);

	start();
	run(600, true, false, 4150);
	check("OFF で長く置いて ON（CHG は High のまま）: 3 秒で充電中", run(3, true, false, 4080), CHARGE_ACTIVE);
	check("その間は充電中のまま", run(600, true, false, 4100), CHARGE_ACTIVE);
	check("OFF に戻すと 3 秒で充電していない", run(3, true, false, 4150), CHARGE_NONE);

	start();
	run(5, true, false, 4150);
	bool dip = false;
	for (int i = 0; i < 50; i++)
	{
		dip |= run(2, true, false, 4050) == CHARGE_ACTIVE;
		dip |= run(3, true, false, 4150) == CHARGE_ACTIVE;
	}
	check("OFF で電圧が 2 秒ずつ下がっても充電中にしない", dip ? CHARGE_ACTIVE : CHARGE_NONE, CHARGE_NONE);

	start();
	check("一瞬だけ低い読みでは変わらない", run(2, true, false, 3700), CHARGE_NONE);
	run(3, true, false, 3940);
	check("境目（3950〜4000）では充電中のまま", run(60, true, false, 3980), CHARGE_ACTIVE);
	check("電圧が読めない時は CHG だけで決める", (run(61, true, false, 3700), run(1, true, false, -1)), CHARGE_ACTIVE);
	start();
	check("電圧が読めず CHG も High なら充電中にしない", run(120, true, false, -1), CHARGE_NONE);
	check("電圧が読めなくても CHG が 1 分 Low なら充電中", run(61, true, true, -1), CHARGE_ACTIVE);

	uint8_t count = 0;
	bool empty = false;
	for (int i = 0; i < BOOT_EMPTY_COUNT; i++)
	{
		empty = boot_battery_empty(&count, 3200);
	}
	check("起動時: ON で空の電池は録音する側", empty ? CHARGE_ACTIVE : CHARGE_NONE, CHARGE_ACTIVE);
	int other[] = {4150, 3750, -1};
	for (int k = 0; k < 3; k++)
	{
		count = 0;
		empty = false;
		for (int i = 0; i < 100; i++)
		{
			empty |= boot_battery_empty(&count, other[k]);
		}
		check(k == 0 ? "起動時: OFF は録音しない側" : k == 1 ? "起動時: 挿してすぐ ON（残りのある電池）は録音しない側"
								     : "起動時: 電圧が読めなければ録音しない側",
		      empty ? CHARGE_ACTIVE : CHARGE_NONE, CHARGE_NONE);
	}
	count = 0;
	empty = false;
	for (int i = 0; i < 40; i++)
	{
		empty |= boot_battery_empty(&count, i % 5 == 4 ? 4150 : 3200);
	}
	check("起動時: 低い読みが途切れたら録音しない側", empty ? CHARGE_ACTIVE : CHARGE_NONE, CHARGE_NONE);

	printf("NG %d件\n", failures);
	return failures != 0;
}
