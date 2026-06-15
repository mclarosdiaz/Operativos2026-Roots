#!/bin/bash

cd "$(dirname "$0")"
ROOT="$(pwd)"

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

if [ ! -x "$ROOT/cambiar_prueba.sh" ]; then
    echo "ERROR: cambiar_prueba.sh no existe o no tiene permisos"
    echo "Ejecutá: chmod +x cambiar_prueba.sh"
    exit 1
fi

if ! command -v x-terminal-emulator >/dev/null 2>&1; then
    echo "ERROR: no encontré x-terminal-emulator"
    exit 1
fi

abrir_terminal() {
    TITULO=$1
    COMANDO=$2

    TMP="/tmp/run_${TITULO}_$$.sh"

    cat > "$TMP" <<EOF
#!/bin/bash

echo "===================================="
echo "$TITULO"
echo "ROOT: $ROOT"
echo "COMANDO:"
echo "$COMANDO"
echo "===================================="
echo ""

$COMANDO

echo ""
echo "===================================="
echo "Finalizó $TITULO"
echo "Presioná ENTER para cerrar..."
read
EOF

    chmod +x "$TMP"

    x-terminal-emulator -T "$TITULO" -e bash "$TMP" &
}

"$ROOT/cambiar_prueba.sh" "$PRUEBA"

echo "=================================="
echo "Ejecutando prueba: $PRUEBA"
echo "ROOT: $ROOT"
echo "CPUs: $CANT_CPUS"
echo "Memory Sticks: $CANT_STICKS"
echo "Tamaño Memory Stick: $TAM_STICK"
echo "IOs: $TIPOS_IO"
echo "=================================="

echo "Verificando ejecutables..."

test -x "$ROOT/kernel_memory/bin/kernel_memory" || { echo "ERROR: falta kernel_memory/bin/kernel_memory"; exit 1; }
test -x "$ROOT/kernel_scheduler/bin/kernel_scheduler" || { echo "ERROR: falta kernel_scheduler/bin/kernel_scheduler"; exit 1; }
test -x "$ROOT/cpu/bin/cpu" || { echo "ERROR: falta cpu/bin/cpu"; exit 1; }
test -x "$ROOT/io/bin/io" || { echo "ERROR: falta io/bin/io"; exit 1; }
test -x "$ROOT/memory_stick/bin/memory_stick" || { echo "ERROR: falta memory_stick/bin/memory_stick"; exit 1; }
test -x "$ROOT/swap/bin/swap" || { echo "ERROR: falta swap/bin/swap"; exit 1; }

echo "Verificando configs activos..."

test -f "$ROOT/kernel_memory/config/memory.config" || { echo "ERROR: falta kernel_memory/config/memory.config"; exit 1; }
test -f "$ROOT/kernel_scheduler/config/kernel.config" || { echo "ERROR: falta kernel_scheduler/config/kernel.config"; exit 1; }
test -f "$ROOT/cpu/src/cpu.config" || { echo "ERROR: falta cpu/src/cpu.config"; exit 1; }
test -f "$ROOT/io/src/io.config" || { echo "ERROR: falta io/src/io.config"; exit 1; }
test -f "$ROOT/memory_stick/config/ms.config" || { echo "ERROR: falta memory_stick/config/ms.config"; exit 1; }
test -f "$ROOT/swap/src/swap.config" || { echo "ERROR: falta swap/src/swap.config"; exit 1; }
test -f "$ROOT/proceso_actual.prc" || { echo "ERROR: falta proceso_actual.prc"; exit 1; }

echo "Archivos OK."

IFS=',' read -ra IOS <<< "$TIPOS_IO"

for TIPO_IO in "${IOS[@]}"
do
    if [[ "$TIPO_IO" != "STDIN" && "$TIPO_IO" != "STDOUT" && "$TIPO_IO" != "SLEEP" ]]; then
        echo "Tipo de IO inválido: $TIPO_IO"
        echo "Los tipos válidos son: STDIN, STDOUT, SLEEP"
        exit 1
    fi
done

# 1) KERNEL MEMORY
# Tu código ya arma: /kernel_memory/config/ + memory.config
abrir_terminal "KERNEL_MEMORY" "cd '$ROOT/kernel_memory' && ./bin/kernel_memory memory.config"

sleep 2

# 2) KERNEL SCHEDULER
# Tu código ya arma: /kernel_scheduler/config/ + kernel.config
abrir_terminal "KERNEL_SCHEDULER" "cd '$ROOT/kernel_scheduler' && ./bin/kernel_scheduler kernel.config '$PRUEBA/proceso.prc'"

sleep 2
# 5) MEMORY STICKS
# Tu código ya arma: /memory_stick/config/ + ms.config
for i in $(seq 1 "$CANT_STICKS")
do
    abrir_terminal "MEMORY_STICK_$i" "cd '$ROOT/memory_stick' && ./bin/memory_stick ms.config $TAM_STICK"
    sleep 1
done
sleep 2


# 4) IOs
# Tu código ya arma: /io/src/ + io.config
for TIPO_IO in "${IOS[@]}"
do
    abrir_terminal "IO_$TIPO_IO" "cd '$ROOT/io' && ./bin/io io.config $TIPO_IO"
    sleep 1
done

sleep 5
# 3) CPUs
# Tu código ya arma: /cpu/src/ + cpu.config
for ID_CPU in $(seq 1 "$CANT_CPUS")
do
    abrir_terminal "CPU_$ID_CPU" "cd '$ROOT/cpu' && ./bin/cpu cpu.config $ID_CPU"
    sleep 1
done



# 6) SWAP
# Tu código ahora arma: /swap/src/ + swap.config
abrir_terminal "SWAP" "cd '$ROOT/swap' && ./bin/swap swap.config"

echo "Módulos levantados."