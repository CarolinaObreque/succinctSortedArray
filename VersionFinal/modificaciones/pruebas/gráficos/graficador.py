import pandas as pd
import matplotlib.pyplot as plt
import io
import os
# ==========================================
# 2. PROCESAMIENTO
# ==========================================
# Cargar datos en DataFrame
# Cargar datos ignorando espacios después de las comas
df = pd.read_csv("../benchmark_final_3versions.csv", skipinitialspace=True)

# FUERZA BRUTA: Limpiar nombres de columnas de cualquier espacio invisible
df.columns = df.columns.str.strip()
# Eliminamos todo lo que sea 2^32 porque es inestable
df = df[df['Potencia_P'] < 32]

# Verificación (Opcional: imprime las columnas para que veas si ya están bien)
print("Columnas encontradas:", df.columns.tolist())

# Operaciones a graficar (Excluyendo MEMORY)
ops_to_plot = ['BUILD', 'INSERT', 'SEARCH_HIT', 'DELETE']

# Definición de las 3 comparaciones solicitadas
# Formato: (Nombre_Comparacion, [Lista_De_Estructuras])
comparisons = [
    ("Comparacion_1_Simple_vs_Log", ["Succint_Simple", "Succint_Log"]),
    ("Comparacion_2_Log_vs_Sqrt", ["Succint_Log", "Succint_Sqrt"]),
    ("Comparacion_3_Log_Sqrt_vs_Vector", ["Succint_Log", "Succint_Sqrt", "Vector"])
]

# Configuración de estilos para diferenciar líneas
styles = {
    'Vector': {'color': 'red', 'marker': 'o', 'linestyle': '--'},
    'Succint_Log': {'color': 'blue', 'marker': 's', 'linestyle': '-'},
    'Succint_Sqrt': {'color': 'green', 'marker': '^', 'linestyle': '-'},
    'Succint_Simple': {'color': 'orange', 'marker': 'D', 'linestyle': ':'}
}

# Crear carpeta de salida si no existe
output_dir = "graficos_benchmark"
if not os.path.exists(output_dir):
    os.makedirs(output_dir)

print(f"Generando gráficos en la carpeta '{output_dir}'...")

# ==========================================
# 3. GENERACIÓN DE GRÁFICOS
# ==========================================
for comp_name, structures in comparisons:
    for op in ops_to_plot:
        plt.figure(figsize=(10, 6))
        
        # Filtrar datos por operación y estructuras de la comparación actual
        subset = df[(df['Operacion'] == op) & (df['Estructura'].isin(structures))]
        
        # Graficar cada estructura
        for struct in structures:
            data = subset[subset['Estructura'] == struct]
            # Ordenar por N_Elementos para que la línea salga bien
            data = data.sort_values(by='N_Elementos')
            
            style = styles.get(struct, {})
            plt.plot(data['N_Elementos'], data['Tiempo_Segundos'], 
                     label=struct, 
                     color=style.get('color'),
                     marker=style.get('marker'),
                     linestyle=style.get('linestyle'),
                     linewidth=2, markersize=6)

        # Configuración Logarítmica (Vital para este rango de datos)
        plt.xscale('log', base=2)
        plt.yscale('log')
        
        # Etiquetas y Títulos
        plt.title(f'{comp_name.replace("_", " ")} - {op}', fontsize=14)
        plt.xlabel('N Elementos (Escala Log Base 2)', fontsize=12)
        plt.ylabel('Tiempo (Segundos) - Escala Log', fontsize=12)
        
        # Grid y Leyenda
        plt.grid(True, which="both", ls="-", alpha=0.5)
        plt.legend(fontsize=11)
        
        # Guardar archivo
        filename = f"{output_dir}/{comp_name}_{op}.png"
        plt.savefig(filename, dpi=300, bbox_inches='tight')
        plt.close()
        print(f"  -> Guardado: {filename}")

print("\n¡Proceso completado! Revisa la carpeta 'graficos_benchmark'.")