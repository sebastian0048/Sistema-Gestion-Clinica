cmake_minimum_required(VERSION 3.16)
project(SistemaGestionClinica LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_GUI "Compilar la interfaz grafica con Qt6 Widgets" OFF)
option(BUILD_TESTS "Compilar la suite de pruebas unitarias" ON)

find_package(SQLite3 REQUIRED)
find_package(OpenSSL REQUIRED)

add_library(ClinicaCore STATIC
    src/storage/SqliteClinicaRepository.cpp
    src/storage/CsvClinicaRepository.cpp
    src/model/ClinicaModel.cpp
    src/controller/ClinicaController.cpp
)
target_include_directories(ClinicaCore PUBLIC include)
target_link_libraries(ClinicaCore PUBLIC OpenSSL::Crypto)
if(TARGET SQLite3::SQLite3)
    target_link_libraries(ClinicaCore PUBLIC SQLite3::SQLite3)
else()
    target_link_libraries(ClinicaCore PUBLIC SQLite::SQLite3)
endif()

add_executable(SistemaClinica-Consola src/main.cpp)
target_link_libraries(SistemaClinica-Consola PRIVATE ClinicaCore)

if(BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)
    add_executable(SistemaClinica-GUI WIN32
        src/gui_main.cpp
        src/view/LoginDialog.cpp
        src/view/SetupAdminDialog.cpp
        src/view/ClinicaWindow.cpp
    )
    target_link_libraries(SistemaClinica-GUI PRIVATE ClinicaCore Qt6::Widgets)
endif()

if(BUILD_TESTS)
    add_executable(SistemaClinica-Tests tests/test_clinica.cpp)
    target_link_libraries(SistemaClinica-Tests PRIVATE ClinicaCore)
endif()
