gambitsjakk: main.cpp sjakk.h nett.h sok.h
	g++ -std=c++17 -O3 -march=native -Wall -Wno-misleading-indentation -o $@ main.cpp
test: gambitsjakk
	./gambitsjakk test
# Windows-versjon (krysskompilert). Går på alle x86-prosessorer med AVX2.
windows:
	x86_64-w64-mingw32-g++-posix -std=c++17 -O3 -march=x86-64-v3 -Wa,-muse-unaligned-vector-move -static -s -Wall -Wno-misleading-indentation -o ../lichess/gambitsjakk.exe main.cpp
