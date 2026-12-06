# BTT (Beat and Tempo Tracking)

From https://github.com/michaelkrzyzaniak/Beat-and-Tempo-Tracking at commit
`c039090f1af771092d95c3ffc402e557940f7384`: `BTT.h`, `LICENSE` and the six C files in `src/` with their headers.
MIT License, see `LICENSE`; any build that ships it must carry that notice.

Unmodified except for what MSVC needs to compile it, which changes nothing on other compilers: variable-length
scratch arrays become `_alloca` under `_MSC_VER`, `rand()` stands in for `random()` there, and two duplicate
semicolons in `STFT.c` are gone.
