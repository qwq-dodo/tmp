# Mode App Pseudocode

## Variables

- a: global baseline distance captured by match mode
- y: real-time measured distance in anti-collision mode
- H_MAX: 180
- match_mode_enabled: false
- anti_collision_mode_enabled: false
- gps_alarm_enabled: false
- gps_report_elapsed_ms: 0

## Initialization

1. Initialize key driver
2. Initialize buzzer driver
3. Initialize ultrasonic driver
4. Initialize GPS driver (9600 baud)
4. Set a = 0
5. Set match_mode_enabled = false
6. Set anti_collision_mode_enabled = false
7. Set gps_alarm_enabled = false
8. Set gps_report_elapsed_ms = 0
7. Turn buzzer off

## Main Loop

1. If KEY1 is pressed on edge:
2. Measure distance by ultrasonic, store to a
3. Set match_mode_enabled = true
4. Turn buzzer on for 0.5 seconds, then turn it off

1. If KEY2 is pressed on edge:
2. Set anti_collision_mode_enabled = true

1. If KEY3 is pressed on edge:
2. Set gps_alarm_enabled = true
3. Force next GPS report to send immediately

1. If anti_collision_mode_enabled is true:
2. If a <= 0, keep buzzer off and skip current cycle
3. Measure distance by ultrasonic, store to y
4. Compute denominator = sqrt(90^2 + a^2)
5. Compute H = 90 * a / denominator + y * 90^2 / denominator
6. If H > H_MAX, turn buzzer on continuously
7. Else, turn buzzer off

1. If gps_alarm_enabled is true:
2. Keep polling GPS bytes each loop
3. Accumulate elapsed time by 50 ms
4. Every 1000 ms:
5. Parse latest RMC sentence
6. If parsed data is valid/useful:
7. Format message: ALARM,GPS,LAT=<latitude><N/S>,LON=<longitude><E/W>
8. Send formatted message via wireless serial link continuously

1. Delay 50 ms
2. Repeat

<!-- KEY3 按下后进入报警上报状态，持续向上位机发送 GPS 坐标。

主要改动如下：

新增 KEY3 报警上报逻辑（持续发送）
入口触发：在 mode_app.c:230 检测 KEY3 边沿按下后启用报警上报。
周期发送：在 mode_app.c:94 每 1000ms 执行一次坐标上报。
GPS 初始化：在 mode_app.c:197 初始化 GPS（9600 波特率）。
报文格式：在 mode_app.c:62 组包为
ALARM,GPS,LAT=纬度+南北,LON=经度+东西
对外状态接口
新增接口声明： mode_app.h:21
新增接口实现： mode_app.c:252 -->
