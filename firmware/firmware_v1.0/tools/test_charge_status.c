// charge_status.c の PC 用テスト。
// gcc -Wall -Wextra -Werror -I src tools/test_charge_status.c src/charge_status.c -o /tmp/t && /tmp/t
#include <stdio.h>
#include "charge_status.h"

static struct charge_status s;
static int64_t now;
static int failures;

// 同じ入力を seconds 秒続けた後の判定
static bool run(int seconds, bool usb, bool chg_low, int mv)
{
	bool charging = false;
	for (int i = 0; i < seconds; i++)
	{
		now += 1000;
		charging = charge_status_update(&s, usb, chg_low, mv, now);
	}
	return charging;
}

static void check(const char *name, bool got, bool want)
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
	check("ON・減った電池: 3 秒で充電中", run(3, true, true, 3700), true);
	check("USB を抜くとすぐ充電中でなくなる", run(1, false, false, 3700), false);
	check("USB なしなら CHG が Low でも充電中でない", run(120, false, true, 3700), false);

	start();
	check("スイッチ OFF（電池なし）: CHG が Low の間も充電中にしない", run(50, true, true, 4150), false);
	check("スイッチ OFF のまま CHG が High になっても同じ", run(600, true, false, 4150), false);
	check("続けて ON（CHG は High のまま）: 電圧で充電中と分かる", run(3, true, false, 3700), true);
	check("充電中に OFF にすると 3 秒で充電中でなくなる", run(3, true, false, 4150), false);

	start();
	check("満充電に近い電池: 1 分までは充電中にしない", run(60, true, true, 4100), false);
	check("満充電に近い電池: 1 分続けば充電中", run(1, true, true, 4100), true);
	check("CHG が High になれば（満充電）充電中でない", run(1, true, false, 4150), false);
	bool flicker = false;
	for (int i = 0; i < 100; i++)
	{
		flicker |= run(5, true, i % 2 == 0, 4150);
	}
	check("CHG が Low と High を行き来しても充電中にしない", flicker, false);

	start();
	check("一瞬だけ低い読みでは変わらない", run(2, true, false, 3700) || run(1, true, false, 4150), false);
	run(3, true, false, 3940);
	check("境目（3950〜4000）では充電中のまま", run(60, true, false, 3980), true);
	check("電圧が読めない時は CHG だけで決める", run(61, true, false, 3700) && run(1, true, false, -1), true);
	start();
	check("電圧が読めず CHG も High なら充電中にしない", run(120, true, false, -1), false);
	check("電圧が読めなくても CHG が 1 分 Low なら充電中", run(61, true, true, -1), true);

	printf("NG %d件\n", failures);
	return failures != 0;
}
