#pragma once

#include <stdbool.h>
#include <stdint.h>

// 「本当に充電しているか」と「起動時に電池が空か」の判定（もみじ庵改修 2026-12）。
// ハードに触らないので PC でテストできる（tools/test_charge_status.c）。
//
// 充電チップ BQ25101 の CHG 信号（P0.17、Low=充電中）だけでは決められない:
// - 電池がつながっていなくても（スイッチ OFF）、USB を挿した後しばらく Low になる
// - 一度 High になった後の再充電では Low にならないことがある（スイッチ OFF → USB → ON の手順で起こりうる）
// そこで電圧と組み合わせる。電池が無い時の電池端子はチップが 4.1〜4.2V に保つ。
//
// 次のどれかで「充電中」:
//   1. 電圧が CHARGE_MV_LOW 未満の読みが続いた（CHARGE_MV_HIGH 以上が続くまで保つ）
//   2. 電圧が急に CHARGE_DROP_MV 以上下がって、そのまま（電池がつながった = スイッチ ON にした）。
//      満充電の後のゆっくりした下がりは数えない
//   3. CHG が Low のまま、下の時間がたった
//      - USB なしで動いている所へ挿した時・2 の後: CHARGE_CHG_CONNECTED_MS（電池がつながっていると分かっている）
//      - いったん High が続いた後: CHARGE_CHG_RELOW_MS
//      - それ以外で USB を挿した直後から: CHARGE_CHG_LOW_MS（電池なしでも Low になるので長く待つ）
// CHG が Low で、まだ決まらない間は「確認中」。
// 「充電していない」は、満充電・スイッチ OFF・電池や配線の不良のどれか（ここでは区別できない）。
// 電流は測っていない。チップが時間切れや故障で止まった時は、1 のせいで「充電中」と出ることがある。
#define CHARGE_MV_LOW 3950
#define CHARGE_MV_HIGH 4000
#define CHARGE_MV_COUNT 3
#define CHARGE_DROP_MV 40
#define CHARGE_HISTORY 5 // 前の 2 回と後の 3 回を比べる
#define CHARGE_CHG_CONNECTED_MS 3000
#define CHARGE_CHG_RELOW_MS 10000
#define CHARGE_CHG_LOW_MS 60000
#define CHARGE_CHG_HIGH_MS 5000 // 「High が続いた」とみなす時間

enum charge_state
{
	CHARGE_NONE,     // 充電していない
	CHARGE_CHECKING, // 確認中
	CHARGE_ACTIVE,   // 充電中
};

struct charge_status
{
	bool battery_low;            // 1 の判定
	uint8_t mv_count;            // 1 の判定を変える読みが続いた回数
	int history[CHARGE_HISTORY]; // 最近の電圧（新しい順）
	uint8_t history_count;
	int drop_below;              // 2 の判定中は、この電圧未満の間「充電中」。判定していなければ 0
	uint8_t drop_end_count;
	bool connected;              // 電池がつながっていると分かっている（次の CHG の Low で使い切る）
	int64_t chg_low_since;       // CHG が Low になった時刻（Low でなければ負）
	int64_t chg_high_since;      // CHG が High になった時刻（High でなければ負）
	int64_t chg_wait_ms;         // 今の Low を待つ時間
};

void charge_status_reset(struct charge_status *s);

// 1 秒ごとに呼ぶ。mv は battery_get_millivolt() の読み（読めなければ負）。
enum charge_state charge_status_update(struct charge_status *s, bool usb, bool chg_low, int mv, int64_t now_ms);

// USB を挿して電源が入った時、「スイッチ ON で電池が空」なら true（→ 録音しながら充電する）。
// スイッチ ON で電池が残っていれば、挿す前から動いているので、ここには来ない。
// スイッチ OFF なら電池端子は 4.1〜4.2V に見える。境目を低くしてあるのは、挿した直後に ON にした時
// （寝る前の手順）を「電池が空」と間違えないため。BOOT_EMPTY_GAP_MS ごとに呼び、true になったら終わり。
#define BOOT_EMPTY_MV 3600
#define BOOT_EMPTY_COUNT 5
bool boot_battery_empty(uint8_t *count, int mv);
