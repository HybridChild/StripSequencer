# Frame cost

What one `Strip::render()` over 60 pixels takes, in CPU cycles. [`tools/frame_cost/`](../tools/frame_cost/README.md) wrote this and says what each scenario does.

## nucleo_h753zi, RGB

480 MHz, GCC 14.3.0 at -Os, Zephyr 4.5.99

| Scenario | First call | Warm, least | Warm, most | Per pixel | Warm, us |
| --- | --: | --: | --: | --: | --: |
| hold | 8399 | 7917 | 7956 | 131 | 16.49 |
| fade | 11707 | 11515 | 11518 | 191 | 23.98 |
| comet | 12422 | 12200 | 12291 | 203 | 25.41 |
| rainbow | 13562 | 13419 | 13422 | 223 | 27.95 |
| longest | 16750 | 16618 | 16620 | 276 | 34.62 |
| overlay | 25025 | 24934 | 24936 | 415 | 51.94 |

## nucleo_h753zi, RGBW

480 MHz, GCC 14.3.0 at -Os, Zephyr 4.5.99

| Scenario | First call | Warm, least | Warm, most | Per pixel | Warm, us |
| --- | --: | --: | --: | --: | --: |
| hold | 8882 | 8398 | 8426 | 139 | 17.49 |
| fade | 13116 | 12892 | 12915 | 214 | 26.85 |
| comet | 13582 | 13350 | 13449 | 222 | 27.81 |
| rainbow | 14701 | 14546 | 14549 | 242 | 30.30 |
| longest | 17321 | 17152 | 17154 | 285 | 35.73 |
| overlay | 27041 | 26946 | 26961 | 449 | 56.13 |
