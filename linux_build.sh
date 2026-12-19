#/bin/bash
mkdir -p build Marooned
rm -rf build/* Marooned/* Marooned_Linux_x86_64.tar.gz

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

cp -r mods Marooned/
cp -r assets Marooned/
cp build/Marooned Marooned/
cp credits.txt Marooned/

# Copy Linux libraries
cp /lib/libstdc++.so.6 Marooned/
cp /lib/libm.so.6 Marooned/
cp /lib/libgcc_s.so.1 Marooned/
cp /lib/libc.so.6 Marooned/

tar -czf Marooned_Linux_x86_64.tar.gz Marooned/*
rm -rf Marooned/