cmake_minimum_required(VERSION 3.20)
project(meu_jogo C)


set(CMAKE_C_STANDARD 11)


# Caminho dos headers e bibliotecas do MSYS2
include_directories(C:/msys64/ucrt64/include)
link_directories(C:/msys64/ucrt64/lib)


add_executable(meu_jogo main.c)


# Vincula o Allegro principal e os principais addons
target_link_libraries(meu_jogo
        allegro
        allegro_main
        allegro_primitives
        allegro_image
        allegro_font
        allegro_ttf
        allegro_audio
        allegro_acodec
        allegro_dialog
)
file(COPY ${CMAKE_SOURCE_DIR}/fundo.png DESTINATION ${CMAKE_BINARY_DIR})