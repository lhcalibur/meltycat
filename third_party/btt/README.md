# BTT

Beat-and-tempo tracking core from [BTT](https://github.com/michaelkrzyzaniak/Beat-and-Tempo-Tracking) at
`c039090f1af771092d95c3ffc402e557940f7384`. The MIT license is in `LICENSE`.
The Windows build uses the six C implementation files included here.

The MSVC changes replace variable-length scratch arrays with equivalent stack
allocation, remove duplicate semicolons in the upstream C declarations, and
select the C runtime random helper on Windows.
