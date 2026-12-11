# Playroom firmware dependencies

- **fm1-base** by Charles Vestal and contributors, and **felucca-bsp** by Leo Kuroshita and contributors. The MPL-2.0 source used for this build is available at the exact [fm1-base revision](https://github.com/charlesvestal/fm1-base/tree/c191340ae6b302e0eb8bd5645d76b09b946ba83e) and [felucca-bsp revision](https://github.com/hugelton/felucca-bsp/tree/34a15b91507691be3cec026fb39f41b902e8379a). [MPL-2.0 text](licenses/MPL-2.0.txt) · [Upstream component notices](https://github.com/charlesvestal/fm1-base/blob/c191340ae6b302e0eb8bd5645d76b09b946ba83e/LICENSING.md).
- **JieLi AC79 AIoT SDK** package components, copyright Zhuhai Jieli Technology Co., Ltd. The build uses the SDK's `uboot.boot`, `cfg_tool.bin` and `eq_cfg_hw.bin`. [SDK source](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK) · [Apache-2.0 text](licenses/Apache-2.0.txt).
- **Barlow Semi Condensed**, copyright The Barlow Project Authors. [SIL Open Font License 1.1 and copyright notice](licenses/Barlow-OFL-1.1.txt).

## Sounds and songs

- The sixteen animal calls in `sounds/animals/` were generated for this project with Google Gemini, then trimmed, denoised and converted to 8-bit mu-law by `tools/pick_calls.py`.
- Every instrument, drum and toy sound is synthesized in `app/sound.c`.
- The eight songs are traditional public-domain nursery melodies.
