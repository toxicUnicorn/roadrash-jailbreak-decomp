# Writes a binary file (a uam shader, .dksh) as a C array: cmake -DIN=x.dksh -DOUT=x.c -DNAME=sym -P embed.cmake
# The array is aligned to 256 bytes, as deko3d wants its shader code (it is copied into code memory anyway)
# Записує двійковий файл (шейдер uam, .dksh) як масив C: cmake -DIN=x.dksh -DOUT=x.c -DNAME=sym -P embed.cmake
# Масив вирівняно на 256 байтів, як deko3d хоче код шейдерів (його однаково копіюємо в пам'ять коду)
file(READ ${IN} hex HEX)
string(LENGTH "${hex}" len)
math(EXPR size "${len} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
file(WRITE ${OUT} "/* generated from ${IN} by embed.cmake */\n"
  "__attribute__((aligned(256))) const unsigned char ${NAME}[] = {${bytes}};\n"
  "const unsigned int ${NAME}_size = ${size};\n")
