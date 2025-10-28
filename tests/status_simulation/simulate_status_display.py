# -*- coding: utf-8 -*-
"""
Status display simulation for 10 operation patterns.
This script emulates the client-side status text logic (as implemented in web_client_js)
so we can verify the displayed messages without hardware.

MotorState mapping:
0 = STOPPED, 1 = RUNNING, 2 = REDUCED_POWER, 3 = EMERGENCY_STOP
"""
from math import atan2, sqrt, pi
from dataclasses import dataclass
from typing import List, Tuple

# Constants derived from web_client_js
DEADZONE_THRESHOLD = 0.15
TURN_THRESHOLD = 0.70

@dataclass
class Scenario:
    name: str
    is_calibrated: bool
    motor_state: int
    x: int  # normalized -100..100 (UI sends)
    y: int  # normalized -100..100 (UI sends)
    note: str = ""


def compute_status_text(is_calibrated: bool, motor_state: int, x: int, y: int) -> str:
    # Mirror client behavior in web_client_js
    # 1) Not calibrated -> instruct to calibrate
    if not is_calibrated:
        return 'STARTボタンを押してキャリブレーションを実行してください'

    # 2) STOPPED -> suppress movement text
    if motor_state == 0:
        return '停止中 (STARTボタンを押して操作を再開してください)'

    # 3) Emergency stop -> UI itself only shows movement-based text, but we prefer an explicit label
    if motor_state == 3:
        return '緊急停止中 (STARTで解除)'

    # Now, compute movement zone
    # Convert from normalized -100..100 input into virtual pixel space
    # Only relative ratio matters for thresholds
    nx = max(-100, min(100, x)) / 100.0
    ny = max(-100, min(100, y)) / 100.0

    # In JS, Y is inverted (up positive)
    # Here we assume y already follows the UI convention (+100 up)
    distance = sqrt(nx * nx + ny * ny)
    # Mirror JS: UI updates only when normalizedDistance > DEADZONE_THRESHOLD
    # So at exactly 0.15, treat as inside deadzone (no movement label)
    if distance <= DEADZONE_THRESHOLD:
        return '停止中'

    # Angle per JS: angle = atan2(-y, x) with original pixel coordinates
    # Given our normalized UI space with +Y up, simulating: atan2(-ny, nx)
    angle = atan2(-ny, nx)

    # Determine if turn zone or forward/back zone
    label = ''
    if distance >= TURN_THRESHOLD:
        # Turn zones (>= 70%)
        angle_deg = angle * 180.0 / pi
        if -15 <= angle_deg <= 15:
            label = '右旋回'
        elif angle_deg > 15 and angle_deg < 165:
            label = '前進'
        elif angle_deg < -15 and angle_deg > -165:
            label = '後退'
        else:
            label = '左旋回'
    else:
        # Forward/backward zones (15%-70%)
        angle_deg = angle * 180.0 / pi
        if -90 <= angle_deg < 90:
            label = '前進'
        else:
            label = '後退'

    # Reduced power mode indicator (mirror UI prefix behavior)
    if motor_state == 2 and label not in ('', '停止中'):
        return '低出力 ' + label
    return label


def run_scenarios() -> List[Tuple[Scenario, str]]:
    scenarios = [
        # 未キャリブレーション
        Scenario('1. 未キャリブレーション・静止', False, 0, 0, 0),
        Scenario('2. 未キャリブレーション・前進操作', False, 0, 0, 80),
        Scenario('3. 未キャリブレーション・後退操作', False, 0, 0, -80),
        Scenario('4. 未キャリブレーション・右旋回', False, 0, 100, 0),
        Scenario('5. 未キャリブレーション・左旋回', False, 0, -100, 0),

        # STOPPED（キャリブレーション済）
        Scenario('6. STOPPED・静止', True, 0, 0, 0),
        Scenario('7. STOPPED・前進操作', True, 0, 0, 80),
        Scenario('8. STOPPED・後退操作', True, 0, 0, -80),
        Scenario('9. STOPPED・右旋回', True, 0, 100, 0),
        Scenario('10. STOPPED・左旋回', True, 0, -100, 0),

        # RUNNING 基本
        Scenario('11. RUNNING・静止', True, 1, 0, 0),
        Scenario('12. RUNNING・デッドゾーン少し内', True, 1, 14, 0),
        Scenario('13. RUNNING・デッドゾーン少し外', True, 1, 16, 0),
        Scenario('14. RUNNING・前進(中)', True, 1, 0, 50),
        Scenario('15. RUNNING・後退(中)', True, 1, 0, -50),
        Scenario('16. RUNNING・右旋回(大)', True, 1, 100, 0),
        Scenario('17. RUNNING・左旋回(大)', True, 1, -100, 0),
        Scenario('18. RUNNING・斜め前右(大)', True, 1, 70, 70),
        Scenario('19. RUNNING・斜め前左(大)', True, 1, -70, 70),
        Scenario('20. RUNNING・斜め後右(大)', True, 1, 70, -70),

        # 低出力（REDUCED_POWER）
        Scenario('21. 低出力・前進(中)', True, 2, 0, 50),
        Scenario('22. 低出力・右旋回(大)', True, 2, 100, 0),
        Scenario('23. 低出力・デッドゾーン', True, 2, 5, 5),

        # 緊急停止
        Scenario('24. 緊急停止・静止', True, 3, 0, 0),
        Scenario('25. 緊急停止・前進操作', True, 3, 0, 80),
        Scenario('26. 緊急停止・右旋回', True, 3, 100, 0),

        # 境界値
        Scenario('27. RUNNING・デッドゾーン境界(ちょうど15%)', True, 1, 15, 0),
        Scenario('28. RUNNING・デッドゾーン直後(16%)', True, 1, 0, 16),
        Scenario('29. RUNNING・ターン境界(ちょうど70%)', True, 1, 70, 0),
        Scenario('30. RUNNING・ターン直後(71%)', True, 1, 71, 0),
    ]
    results = []
    for sc in scenarios:
        status = compute_status_text(sc.is_calibrated, sc.motor_state, sc.x, sc.y)
        results.append((sc, status))
    return results


def format_results_md(results: List[Tuple[Scenario, str]]) -> str:
    lines = []
    lines.append('# 状態通知 30パターン シミュレーション結果')
    lines.append('')
    lines.append('| 番号/シナリオ | is_calibrated | motor_state | 入力(x,y) | 表示ステータス | 備考 |')
    lines.append('|---|---:|---:|---:|---|---|')
    for sc, status in results:
        lines.append(f"| {sc.name} | {sc.is_calibrated} | {sc.motor_state} | ({sc.x},{sc.y}) | {status} | {sc.note} |")
    lines.append('')
    lines.append('凡例: motor_state = 0:STOPPED, 1:RUNNING, 2:REDUCED_POWER, 3:EMERGENCY_STOP')
    return '\n'.join(lines)


# =============================
# Power-on flow simulations
# =============================

# Motor states: 0=STOPPED, 1=RUNNING, 2=REDUCED_POWER, 3=EMERGENCY_STOP
# Connection status (string, simplified): DISC, CONN, RECON, LOST

@dataclass
class SimState:
    is_calibrated: bool = False
    is_calibrating: bool = False
    motor_state: int = 0
    connection: str = 'DISC'


def server_message_for_status(state: SimState) -> str:
    # Mirrors WebServerManager::status message logic
    if state.is_calibrating:
        return 'キャリブレーション実行中です。完了までお待ちください…'
    if state.is_calibrated:
        if state.motor_state == 1:
            return '運転中です。'
        elif state.motor_state == 3:
            return '緊急停止中です。STARTを押して解除してください。'
        else:
            return '操作可能です。STARTを押して開始してください。'
    else:
        return 'STARTを押してキャリブレーションを実行してください。'


def process_step(state: SimState, step: str) -> str:
    # Returns user-visible message (if any) for the step
    if step == 'power_on':
        state.is_calibrated = False
        state.is_calibrating = False
        state.motor_state = 0
        state.connection = 'DISC'
        return ''
    if step == 'http_open':
        # HTML配信のみ（UIの文言は未確定なので空）
        return ''
    if step == 'ws_connect':
        state.connection = 'CONN'
        state.motor_state = 0
        return 'サーバーに接続しました。STARTを押して開始してください。'
    if step == 'status_check':
        return server_message_for_status(state)
    if step == 'press_start':
        if not state.is_calibrated and not state.is_calibrating:
            state.is_calibrating = True
            return '初回キャリブレーション中です…'
        elif state.motor_state == 3:
            # Clear emergency stop (first START)
            state.motor_state = 0
            return '緊急停止を解除しました。再度STARTを押して操作を再開してください。'
        else:
            # Resume/start
            state.motor_state = 1
            return 'モーター制御を開始しました。ジョイスティックで操作できます。'
    if step == 'calibrating_complete':
        state.is_calibrating = False
        state.is_calibrated = True
        state.motor_state = 0
        return 'キャリブレーション完了。STARTボタンを押して操作を開始してください。'
    if step == 'press_stop':
        state.motor_state = 0
        return 'モーターは停止しました。再開するにはSTARTを押してください。'
    if step == 'joystick_move':
        # No direct server message in this test harness
        return ''
    if step == 'phys_estop':
        state.motor_state = 3
        return '緊急停止中 (物理ボタン)'
    if step == 'reconnect_start':
        state.connection = 'RECON'
        state.motor_state = 2
        return 'コントローラーとの接続が切れました。再接続を試みます。'
    if step == 'reconnect_timeout':
        state.connection = 'LOST'
        state.motor_state = 3
        # 実装上はブロードキャストなしだが、説明目的のメモ
        return '再接続失敗→緊急停止'
    if step == 'ws_reconnect':
        state.connection = 'CONN'
        state.motor_state = 0
        return 'サーバーに接続しました。STARTを押して開始してください。'
    return ''


@dataclass
class FlowScenario:
    name: str
    steps: Tuple[str, ...]


def run_flow(scn: FlowScenario) -> Tuple[FlowScenario, SimState, Tuple[str, ...]]:
    st = SimState()
    messages: list[str] = []
    for step in scn.steps:
        msg = process_step(st, step)
        if msg:
            messages.append(msg)
    return scn, st, tuple(messages)


def run_power_on_flows() -> list[Tuple[FlowScenario, SimState, Tuple[str, ...]]]:
    flows: list[FlowScenario] = [
        FlowScenario('F01: 起動→WS接続→状態確認', ('power_on','ws_connect','status_check')),
        FlowScenario('F02: 起動→WS接続→START(初回)→完了→状態確認', ('power_on','ws_connect','press_start','calibrating_complete','status_check')),
        FlowScenario('F03: キャリブ完了後→STARTで運転開始', ('power_on','ws_connect','press_start','calibrating_complete','press_start')),
        FlowScenario('F04: 運転→STOP', ('power_on','ws_connect','press_start','calibrating_complete','press_start','joystick_move','press_stop')),
        FlowScenario('F05: STOP→STARTで再開', ('power_on','ws_connect','press_start','calibrating_complete','press_start','press_stop','press_start')),
        FlowScenario('F06: 運転中→物理E-STOP→2回STARTで復帰', ('power_on','ws_connect','press_start','calibrating_complete','press_start','phys_estop','press_start','press_start')),
        FlowScenario('F07: 運転中→再接続成功', ('power_on','ws_connect','press_start','calibrating_complete','press_start','reconnect_start','ws_reconnect','status_check')),
        FlowScenario('F08: 運転中→再接続失敗→E-STOP', ('power_on','ws_connect','press_start','calibrating_complete','press_start','reconnect_start','reconnect_timeout','status_check')),
        FlowScenario('F09: 再接続失敗後→再接続→STARTで再開', ('power_on','ws_connect','press_start','calibrating_complete','press_start','reconnect_start','reconnect_timeout','ws_reconnect','press_start','press_start')),
        FlowScenario('F10: WS切断→再接続直後の状態確認', ('power_on','ws_connect','status_check','reconnect_start','ws_reconnect','status_check')),
        FlowScenario('F11: STOP状態での状態確認', ('power_on','ws_connect','status_check')),
        FlowScenario('F12: カリブ進行中の状態確認', ('power_on','ws_connect','press_start','status_check')),
        FlowScenario('F13: カリブ完了→START忘れ', ('power_on','ws_connect','press_start','calibrating_complete','status_check')),
        FlowScenario('F14: 運転→小休止(停止)→運転再開', ('power_on','ws_connect','press_start','calibrating_complete','press_start','press_stop','press_start')),
        FlowScenario('F15: 運転開始直後の状態確認', ('power_on','ws_connect','press_start','calibrating_complete','press_start','status_check')),
        FlowScenario('F16: 物理E-STOPのみ', ('power_on','ws_connect','press_start','calibrating_complete','press_start','phys_estop','status_check')),
        FlowScenario('F17: 再接続待機中の状態確認', ('power_on','ws_connect','press_start','calibrating_complete','press_start','reconnect_start','status_check')),
        FlowScenario('F18: 再接続失敗→復帰の最短フロー', ('power_on','ws_connect','press_start','calibrating_complete','press_start','reconnect_start','reconnect_timeout','ws_reconnect','press_start')),
        FlowScenario('F19: 起動→HTTPのみ→WS接続', ('power_on','http_open','ws_connect','status_check')),
        FlowScenario('F20: 起動→WS接続→連続START（2回目は運転開始）', ('power_on','ws_connect','press_start','calibrating_complete','press_start','press_start')),
    ]

    outputs = []
    for scn in flows:
        outputs.append(run_flow(scn))
    return outputs


def format_flow_results_md(results: list[Tuple[FlowScenario, SimState, Tuple[str, ...]]]) -> str:
    lines = []
    lines.append('# 電源投入後の想定操作 20パターン シミュレーション結果')
    lines.append('')
    lines.append('| 番号/シナリオ | 最終状態(motor,calib,conn) | メッセージ推移 |')
    lines.append('|---|---|---|')
    for idx, (scn, st, msgs) in enumerate(results, start=1):
        final_state = f"m={st.motor_state}, cal={'Y' if st.is_calibrated else 'N'}{('/C' if st.is_calibrating else '')}, conn={st.connection}"
        msg_chain = ' / '.join(msgs) if msgs else '(なし)'
        lines.append(f"| F{idx:02d}. {scn.name} | {final_state} | {msg_chain} |")
    return '\n'.join(lines)


def main():
    results = run_scenarios()
    md = format_results_md(results)

    flow_results = run_power_on_flows()
    md += "\n\n" + format_flow_results_md(flow_results)

    print(md)
    # Write to project root test report for easy viewing
    import os
    script_dir = os.path.dirname(os.path.abspath(__file__))
    out_path = os.path.normpath(os.path.join(script_dir, '..', '..', 'TESTS_status_display.md'))
    with open(out_path, 'w', encoding='utf-8') as f:
        f.write(md)


if __name__ == '__main__':
    main()
