# Frame cost

What one `Strip::render()` over 60 pixels takes, in CPU cycles. [`tools/frame_cost/`](../tools/frame_cost/README.md) wrote this and says what each scenario does.

## nucleo_h753zi, RGB

480 MHz, GCC 14.3.0 at -Os, Zephyr 4.5.99

| Scenario | First call | Warm, least | Warm, most | Per pixel | Warm, us |
| --- | --: | --: | --: | --: | --: |
| hold | 8960 | 8513 | 8516 | 141 | 17.73 |
| fade | 12402 | 12238 | 12252 | 203 | 25.49 |
| comet | 12965 | 12788 | 12863 | 213 | 26.64 |
| rainbow | 14145 | 14037 | 14038 | 233 | 29.24 |
| longest | 17342 | 17218 | 17232 | 286 | 35.87 |
| overlay | 26199 | 26136 | 26150 | 435 | 54.45 |

## nucleo_h753zi, RGBW

480 MHz, GCC 14.3.0 at -Os, Zephyr 4.5.99

| Scenario | First call | Warm, least | Warm, most | Per pixel | Warm, us |
| --- | --: | --: | --: | --: | --: |
| hold | 9447 | 8931 | 8939 | 148 | 18.60 |
| fade | 13922 | 13677 | 13694 | 227 | 28.49 |
| comet | 14231 | 14008 | 14113 | 233 | 29.18 |
| rainbow | 15368 | 15224 | 15239 | 253 | 31.71 |
| longest | 17990 | 17812 | 17827 | 296 | 37.10 |
| overlay | 28393 | 28291 | 28293 | 471 | 58.93 |
