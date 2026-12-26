#pragma once

#include <stdbool.h>
#include <stdint.h>

// 「本当に充電しているか」の判定（もみじ庵改修 2026-12-25）。ハードに触らないので PC でテストできる
// （tools/test_charge_status.c）。
//
// 充電チップ BQ25101 の CHG 信号（P0.17、Low=充電中）だけでは決められない:
// - 電池がつながっていなくても（スイッチ OFF）、USB を挿した後しばらく Low になる
// - 一度 High になった後の再充電では Low にならないことがある（スイッチ OFF → USB → ON の手順で起こりうる）
// そこで電圧と組み合わせる。電池が無い時の電池端子はチップが 4.1〜4.2V に保つので、
// それよりはっきり低い電圧が続けば「電池がつながっていて、充電される状態」と分かる。
//
// 次のどちらかで「充電中」:
//   1. 電圧が CHARGE_MV_LOW 未満の読みが続いた（CHARGE_MV_HIGH 以上が続くまで保つ）
//   2. CHG がずっと Low（残りの多い電池）。USB を挿した直後からの Low は、電池なしでも出るので 1 分待つ。
//      ただし、USB なしで動いている所へ挿した時は、電池がつながっていると分かっているので 3 秒でよい。
//      いったん High が続いた後の Low は、電池がつながった（スイッチ ON にした）合図なので 10 秒だけ待つ
// CHG が Low で、まだどちらとも決まらない間は「確認中」。
// 「充電中でない」は、満充電・スイッチ OFF・電池や配線の不良のどれか（ここでは区別できない）。
// 電流は測っていない。チップが時間切れや故障で止まった時は、1 のせいで「充電中」と出ることがある。
#define CHARGE_MV_LOW 3950
#define CHARGE_MV_HIGH 4000
#define CHARGE_MV_COUNT 3
#define CHARGE_CHG_LOW_MS 60000
#define CHARGE_CHG_RELOW_MS 10000 // いったん High が続いた後の Low を待つ時間
#define CHARGE_CHG_ON_BATTERY_MS 3000 // 電池で動いている所へ USB を挿した時の Low を待つ時間
#define CHARGE_CHG_HIGH_MS 5000   // 「High が続いた」とみなす時間

enum charge_state
{
	CHARGE_NONE,     // 充電していない
	CHARGE_CHECKING, // 確認中
	CHARGE_ACTIVE,   // 充電中
};

struct charge_status
{
	bool battery_low;      // 1 の判定
	uint8_t mv_count;      // 判定を変える読みが続いた回数
	int64_t chg_low_since;  // CHG が Low になった時刻（Low でなければ負）
	int64_t chg_high_since; // CHG が High になった時刻（High でなければ負）
	bool was_on_battery;    // USB なしで動いていた（挿した後の最初の Low で使い切る）
	int64_t chg_wait_ms;    // 今の Low を待つ時間
};

void charge_status_reset(struct charge_status *s);

// 1 秒ごとに呼ぶ。mv は battery_get_millivolt() の読み（読めなければ負）。
enum charge_state charge_status_update(struct charge_status *s, bool usb, bool chg_low, int mv, int64_t now_ms);
