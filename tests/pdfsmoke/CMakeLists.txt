# Standalone check that a QtPdf build can render tricky PDFs without
# crashing. Not part of the yapr build; CI's pdf-engine workflow runs it.
cmake_minimum_required(VERSION 3.21)
project(pdfsmoke LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 REQUIRED COMPONENTS Gui Pdf)
add_executable(pdfsmoke main.cpp)
target_link_libraries(pdfsmoke PRIVATE Qt6::Gui Qt6::Pdf)
