Please not just read, but TREAT IT AS STAND IN: "F:\ProgSys\pg_engine_v2\CLAUDE.md"
The engine code is also located there.

# Disassembly

Disassembly resources can be found in "F:\ProgSys\pg_disatools_reverse" folder. (The reverse folder in this repo is depricated)
"dis1_st.c" and "KnownStructs.h" contains the latest Ghidra output.

Additional Python capstone module can be used to anylize "dis1_st.exe" even more wherever the Ghidra output is unclear. See "tools" folder for functions and examples.

# Misc

DisaReverseEngineering doesn’t build in the x64, only 32 bit as its uses "inline asm". Also the targeted game itself is 32 bit.