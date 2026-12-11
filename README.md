# Sistema de Gestión Clínica

![Arquitectura](https://img.shields.io/badge/Arquitectura-MVC%20%2B%208%20Patrones-0f4c5c?style=flat-square)
![Almacenamiento](https://img.shields.io/badge/Almacenamiento-Intercambiable-0a3642?style=flat-square)
![Tests](https://img.shields.io/badge/Pruebas-174%20verificaciones%20OK-1d7a8c?style=flat-square)

Aplicación para la gestión integral de consultas clínicas, pacientes, médicos, tarifas por seguro, caja y auditoría. Implementa la arquitectura **Modelo-Vista-Controlador** con almacenamiento intercambiable, autenticación por roles, dos vistas independientes de escritorio y consola, y ocho patrones de diseño orientados a objetos.

---
# Integrantes : 
- Keneth Sebastian Cutimbo Quispe
- Johan Hugo Vilca Flores


## Características principales

- **Almacenamiento desacoplado e intercambiable:** mediante `IClinicaRepository` en `storage/`, permite alternar entre motor relacional con claves foráneas e índices en `sql/schema.sql` y archivos de texto con `--storage=sqlite` o `--storage=csv`, sin modificar el modelo, el controlador ni las vistas.
- **Autenticación y control de acceso por roles:** `ClinicaControllerProxy` gestiona contraseñas cifradas con sal aleatoria, configuración guiada del primer administrador sin claves fijas en el código, bloqueo temporal tras intentos fallidos y dos roles:
  - `Administrador`: acceso completo, eliminación de consultas, gestión de médicos y usuarios, exportación de reportes y consulta de auditoría.
  - `Recepcionista`: registro y edición de pacientes y consultas, filtros, cambios de estado y resumen de caja.
- **CRUD completo y ciclo de vida controlado:** `IEstadoConsultaState` regula el registro, consulta, edición y eliminación con transiciones válidas entre Programada, Atendida y Cancelada, además de la validación clínica de edad en Pediatría.
- **Tarifas extensibles:** combina Strategy, Decorator y Factory Method para aplicar seguros base y modificadores opcionales:
  - Seguros base: Particular (0 %), Seguro privado (-20 %) y SIS (-50 %).
  - Modificadores combinables: Adulto mayor (-10 %), Emergencia nocturna (+15 %) y Copago laboratorio (+S/ 25.00).
- **Deshacer operaciones:** historial en pila con el patrón Command que revierte registro, edición, cambio de estado y eliminación de consultas, limpiándose automáticamente al cerrar sesión.
- **Actualización reactiva y trazabilidad:** mediante Observer, las vistas se refrescan automáticamente ante cambios del modelo y cada acción queda registrada en la auditoría.
- **Reportes y filtros combinados:** búsqueda por nombre o DNI, especialidad, seguro y estado, más exportación de reportes en CSV y HTML.

---

## Estructura del proyecto

```text
include/
├── command/       # Comandos para historial y deshacer
├── controller/    # Controlador y servicio principal
├── factory/       # Fábricas de almacenamiento y estrategias de tarifa
├── model/         # Entidades de dominio, estados y ClinicaModel
├── observer/      # Observadores para actualización reactiva y auditoría
├── proxy/         # Proxy de autenticación y permisos por rol
├── security/      # Cifrado de contraseñas con sal
├── storage/       # Repositorios intercambiables y generador de datos demo
├── strategy/      # Estrategias de seguro y decoradores de tarifa
├── validation/    # Validación de entradas y datos clínicos
└── view/          # Vistas de escritorio: login, configuración inicial y ventana principal
sql/
└── schema.sql     # Esquema relacional de base de datos
src/               # Implementación del núcleo, consola y vistas
tests/             # Suite de pruebas unitarias sobre ambos motores de almacenamiento
docs/
├── index.html     # Portal web del proyecto en GitHub Pages
├── capturas/      # Capturas de la aplicación en funcionamiento
├── presentacion/  # Presentación PPTX, diapositivas y visor web interactivo
└── uml/           # Diagramas UML de arquitectura MVC y clases
```

---

## Patrones de diseño implementados

| Categoría | Patrón | Clases principales | Propósito |
| --- | --- | --- | --- |
| Arquitectónico | **MVC** | `model/`, `view/`, `ClinicaController` | Separa datos, vistas de escritorio y consola, y lógica de negocio. |
| Creacional | **Factory Method** | `RepositorioFactory`, `TarifaStrategyFactory` | Instancia motores de almacenamiento y cadenas de tarifas. |
| Estructural | **Repository** | `IClinicaRepository`, `SqliteClinicaRepository`, `CsvClinicaRepository` | Permite cambiar el motor de datos sin tocar el controlador ni el modelo. |
| Estructural | **Proxy** | `ClinicaControllerProxy` | Exige sesión iniciada, controla bloqueo temporal y valida permisos por rol. |
| Estructural | **Decorator** | `TarifaDecorator` y 3 decoradores concretos | Combina recargos y descuentos dinámicamente. |
| Comportamiento | **Strategy** | `TarifaStrategy` | Encapsula el cálculo según tipo de seguro. |
| Comportamiento | **Observer** | `IClinicaObserver`, `ClinicaWindow` | Notifica cambios en vivo a la vista y a la auditoría. |
| Comportamiento | **Command** | `IComandoClinica`, `HistorialComandos` | Implementa Deshacer con pila de comandos. |
| Comportamiento | **State** | `IEstadoConsultaState` | Controla transiciones válidas y editabilidad de citas. |

---

## Capturas de la aplicación

| Inicio de sesión | Gestión de consultas |
| :---: | :---: |
| ![Login](docs/capturas/01_login.png) | ![Consultas](docs/capturas/02_consultas.png) |

| Pacientes e historial clínico | Caja, reportes y auditoría |
| :---: | :---: |
| ![Pacientes](docs/capturas/03_pacientes.png) | ![Caja](docs/capturas/04_caja_reportes.png) |

---

## Compilación y ejecución

### Requisitos
- Compilador C++17 como `g++`, `clang++` o MinGW-w64 y **CMake >= 3.16**
- Bibliotecas de desarrollo de **SQLite3** y **OpenSSL**
- **Qt 6 Widgets**, opcional al compilar con `-DBUILD_GUI=ON`

### Linux
```bash
cmake -S . -B build -DBUILD_GUI=ON -DBUILD_TESTS=ON
cmake --build build -j$(nproc)

# Ejecutar pruebas unitarias
./build/SistemaClinica-Tests

# Ejecutar interfaz de escritorio
./build/SistemaClinica-GUI

# Ejecutar versión consola (--storage=sqlite o --storage=csv)
./build/SistemaClinica-Consola --storage=sqlite
```

### Windows (MinGW-w64 / MSYS2 UCRT64)
```bash
cmake -S . -B build -G Ninja -DBUILD_GUI=ON -DBUILD_TESTS=ON
cmake --build build
./build/SistemaClinica-Tests.exe
./build/SistemaClinica-GUI.exe
```

---

## Diagramas UML y esquema relacional

| Arquitectura MVC | Diagrama de Clases |
| :---: | :---: |
| ![Diagrama MVC](docs/uml/diagrama_mvc.svg) | ![Diagrama de Clases](docs/uml/diagrama_clases.svg) |

### Esquema de base de datos

![Esquema Relacional SQLite3](docs/uml/diagrama_bd.svg)

---

## Portal web

[https://sebastian0048.github.io/Sistema-Gestion-Clinica/](https://sebastian0048.github.io/Sistema-Gestion-Clinica/)
