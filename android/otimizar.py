#!/usr/bin/env python3
"""Acrescenta otimizacao ao CMakeLists gerado pelo Projucer.

O Gradle compila com RelWithDebInfo, que termina em -O2; opcoes no alvo vem depois
e valem. A captura NAM, a parte mais pesada, usa -Ofast (como o proprio NAM faz).
Uso: otimizar.py <CMakeLists.txt> <pasta do NeuralAmpModelerCore>
"""
import pathlib, sys

cmake, nam = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]).resolve()
sources = "\n".join(f'    "{f}"' for f in sorted((nam / "NAM").rglob("*.cpp")))
cmake.write_text(cmake.read_text() + f"""
# Coroa Amp
target_compile_options(${{BINARY_NAME}} PRIVATE -O3)
set_property(SOURCE
{sources}
    APPEND PROPERTY COMPILE_OPTIONS -Ofast)
""")
print("otimizar: ok")
