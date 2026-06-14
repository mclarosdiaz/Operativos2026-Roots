#!/bin/bash

PRUEBA=$1
ROOT=$(pwd)

if [ -z "$PRUEBA" ]; then
    echo "Uso: ./cambiar_prueba.sh NOMBRE_PRUEBA"
    echo "Ejemplo: ./cambiar_prueba.sh MEMORIA_PRE_0"
    exit 1
fi

BASE="$ROOT/pruebas/$PRUEBA"

if [ ! -d "$BASE" ]; then
    echo "No existe la carpeta $BASE"
    exit 1
fi

echo "Verificando archivos de la prueba..."

test -f "$BASE/cpu.config" || { echo "Falta $BASE/cpu.config"; exit 1; }
test -f "$BASE/io.config" || { echo "Falta $BASE/io.config"; exit 1; }
test -f "$BASE/memory.config" || { echo "Falta $BASE/memory.config"; exit 1; }
test -f "$BASE/kernel.config" || { echo "Falta $BASE/kernel.config"; exit 1; }
test -f "$BASE/ms.config" || { echo "Falta $BASE/ms.config"; exit 1; }
test -f "$BASE/swap.config" || { echo "Falta $BASE/swap.config"; exit 1; }

# Configs con rutas absolutas
ln -sfn "$BASE/cpu.config" cpu/src/cpu.config
ln -sfn "$BASE/io.config" io/src/io.config
ln -sfn "$BASE/memory.config" kernel_memory/config/memory.config
ln -sfn "$BASE/kernel.config" kernel_scheduler/config/kernel.config
ln -sfn "$BASE/ms.config" memory_stick/config/ms.config
ln -sfn "$BASE/swap.config" swap/src/swap.config

# Archivo .prc de la prueba
PRC=$(find "$BASE" -maxdepth 1 -name "*.prc" | head -n 1)

if [ -n "$PRC" ]; then
    ln -sfn "$PRC" proceso_actual.prc
    echo "Proceso actual: $PRC"
else
    echo "Aviso: no se encontró ningún .prc dentro de $BASE"
fi

echo "Prueba activa: $PRUEBA"
echo "Configs actualizados."