cmake_minimum_required(VERSION 3.16)

# Compilador cruzado para ARM (precisa vir antes do project)
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

project(slider C)

# Caminhos (o SDK fica duas pastas acima, como no Makefile do professor)
set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/../../Gecko_SDK/platform)
set(JLINK_EXE "C:/Program Files/SEGGER/JLink_V984/JLink.exe"
    CACHE FILEPATH "Caminho do JLink.exe")

# Todos os .c da pasta (igual ao wildcard do Makefile)
file(GLOB SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.c)

add_executable(${PROJECT_NAME} ${SOURCES})
set_target_properties(${PROJECT_NAME} PROPERTIES SUFFIX ".axf")

target_compile_definitions(${PROJECT_NAME} PRIVATE EFM32GG990F1024)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${SDK}/Device/SiliconLabs/EFM32GG/Include
    ${SDK}/CMSIS/Core/Include)

set(CPU_FLAGS -mcpu=cortex-m3 -mthumb)

target_compile_options(${PROJECT_NAME} PRIVATE
    ${CPU_FLAGS} -Os -g -Wall -ffunction-sections -fdata-sections)

target_link_options(${PROJECT_NAME} PRIVATE
    ${CPU_FLAGS}
    -T${CMAKE_CURRENT_SOURCE_DIR}/efm32gg.ld
    --specs=nosys.specs
    -Wl,--gc-sections
    -Wl,-Map=${PROJECT_NAME}.map)

# Reconstroi se o script de linker mudar
set_target_properties(${PROJECT_NAME} PROPERTIES
    LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/efm32gg.ld)

# Mostra o tamanho depois de linkar
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND arm-none-eabi-size $<TARGET_FILE:${PROJECT_NAME}>)

# Script do J-Link gerado automaticamente com o caminho certo do .axf
file(GENERATE OUTPUT ${CMAKE_BINARY_DIR}/flash.jlink
     CONTENT "r\nh\nloadfile $<TARGET_FILE:${PROJECT_NAME}>\nr\ng\nexit\n")

# Alvo "flash": compila e grava na placa
add_custom_target(flash
    COMMAND ${JLINK_EXE} -Device EFM32GG990F1024 -If SWD -Speed 4000
            -AutoConnect 1 -CommanderScript ${CMAKE_BINARY_DIR}/flash.jlink
    DEPENDS ${PROJECT_NAME}
    VERBATIM)
