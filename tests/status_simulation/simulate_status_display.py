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
    if distance < DEADZONE_THRESHOLD:
        return '停止中'

    # Angle per JS: angle = atan2(-y, x) with original pixel coordinates
    # Given our normalized UI space with +Y up, simulating: atan2(-ny, nx)
    angle = atan2(-ny, nx)

    # Determine if turn zone or forward/back zone
    if distance >= TURN_THRESHOLD:
        # Turn zones (>= 70%)
        angle_deg = angle * 180.0 / pi
        if -15 <= angle_deg <= 15:
            return '右旋回'
        elif angle_deg > 15 and angle_deg < 165:
            return '前進'
        elif angle_deg < -15 and angle_deg > -165:
            return '後退'
        else:
            return '左旋回'
    else:
        # Forward/backward zones (15%-70%)
        angle_deg = angle * 180.0 / pi
        if -90 <= angle_deg < 90:
            return '前進'
        else:
            return '後退'


def run_scenarios() -> List[Tuple[Scenario, str]]:
    scenarios = [
        Scenario('1. 未キャリブレーション・静止', False, 0, 0, 0),
        Scenario('2. 未キャリブレーション・前進操作', False, 0, 0, 80),
        Scenario('3. キャリブレーション済・STOPPEDで前進操作', True, 0, 0, 80),
        Scenario('4. キャリブレーション済・STOPPEDで静止', True, 0, 0, 0),
        Scenario('5. RUNNING・デッドゾーン内', True, 1, 5, 5),
        Scenario('6. RUNNING・前進(中)', True, 1, 0, 50),
        Scenario('7. RUNNING・後退(中)', True, 1, 0, -50),
        Scenario('8. RUNNING・右旋回(大)', True, 1, 100, 0),
        Scenario('9. RUNNING・左旋回(大)', True, 1, -100, 0),
        Scenario('10. 緊急停止中・前進操作', True, 3, 0, 80),
    ]
    results = []
    for sc in scenarios:
        status = compute_status_text(sc.is_calibrated, sc.motor_state, sc.x, sc.y)
        results.append((sc, status))
    return results


def format_results_md(results: List[Tuple[Scenario, str]]) -> str:
    lines = []
    lines.append('# 状態通知 10パターン シミュレーション結果')
    lines.append('')
    lines.append('| 番号/シナリオ | is_calibrated | motor_state | 入力(x,y) | 表示ステータス | 備考 |')
    lines.append('|---|---:|---:|---:|---|---|')
    for sc, status in results:
        lines.append(f"| {sc.name} | {sc.is_calibrated} | {sc.motor_state} | ({sc.x},{sc.y}) | {status} | {sc.note} |")
    lines.append('')
    lines.append('凡例: motor_state = 0:STOPPED, 1:RUNNING, 2:REDUCED_POWER, 3:EMERGENCY_STOP')
    return '\n'.join(lines)


def main():
    results = run_scenarios()
    md = format_results_md(results)
    print(md)
    # Write to project root test report for easy viewing
    import os
    script_dir = os.path.dirname(os.path.abspath(__file__))
    out_path = os.path.normpath(os.path.join(script_dir, '..', '..', 'TESTS_status_display.md'))
    with open(out_path, 'w', encoding='utf-8') as f:
        f.write(md)


if __name__ == '__main__':
    main()
