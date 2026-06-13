#!/bin/bash

PRUEBA=$1
CANT_CPUS=${2:-1}
CANT_STICKS=${3:-1}
TAM_STICK=${4:-256}
TIPOS_IO=${5:-STDIN}

if [ -z "$PRUEBA" ]; then
    echo "Uso:"
    echo "./ejecutar_prueba.sh PRUEBA [CANT_CPUS] [CANT_STICKS] [TAM_STICK] [TIPOS_IO]"
    echo ""
    echo "Ejemplos:"
    echo "./ejecutar_prueba.sh PLANI_PRE_0"
    echo "./ejecutar_prueba.sh MEMORIA_PRE_0 1 1 256 STDIN"
    echo "./ejecutar_prueba.sh MEMORIA_PRE_1 2 3 128 STDIN,STDOUT,SLEEP"
    exit 1
fi

if ! command -v x-terminal-emulator >/dev/null 2>&1; then
    echo "Error: no encontré x-terminal-emulator."
    echo "Probá instalar una terminal con:"
    echo "sudo apt install xfce4-terminal"
    exit 1
fi

abrir_terminal() {
    TITULO=$1
    COMANDO=$2

    x-terminal-emulator -T "$TITULO" -e "bash -c '$COMANDO; exec bash'" &
}

./cambiar_prueba.sh "$PRUEBA"

echo "=================================="
echo "Ejecutando prueba: $PRUEBA"
echo "CPUs: $CANT_CPUS"
echo "Memory Sticks: $CANT_STICKS"
echo "Tamaño Memory Stick: $TAM_STICK"
echo "IOs: $TIPOS_IO"
echo "=================================="

# 1) KERNEL MEMORY
abrir_terminal "KERNEL_MEMORY" "cd kernel_memory && ./bin/kernel_memory config/memory.config"

sleep 1

# 2) KERNEL SCHEDULER
abrir_terminal "KERNEL_SCHEDULER" "cd kernel_scheduler && ./bin/kernel_scheduler config/kernel.config ../proceso_actual.prc"

sleep 1

# 3) CPUs
for ID_CPU in $(seq 1 "$CANT_CPUS")
do
    abrir_terminal "CPU_$ID_CPU" "cd cpu && ./bin/cpu src/cpu.config $ID_CPU"
    sleep 1
done

# 4) IOs
IFS=',' read -ra IOS <<< "$TIPOS_IO"

for TIPO_IO in "${IOS[@]}"
do
    if [[ "$TIPO_IO" != "STDIN" && "$TIPO_IO" != "STDOUT" && "$TIPO_IO" != "SLEEP" ]]; then
        echo "Tipo de IO inválido: $TIPO_IO"
        echo "Los tipos válidos son: STDIN, STDOUT, SLEEP"
        exit 1
    fi

    abrir_terminal "IO_$TIPO_IO" "cd io && ./bin/io src/io.config $TIPO_IO"
    sleep 1
done

# 5) MEMORY STICKS
for i in $(seq 1 "$CANT_STICKS")
do
    abrir_terminal "MEMORY_STICK_$i" "cd memory_stick && ./bin/memory_stick config/ms.config $TAM_STICK"
    sleep 1
done

# 6) SWAP
abrir_terminal "SWAP" "cd swap && ./bin/swap"

echo "Módulos levantados."