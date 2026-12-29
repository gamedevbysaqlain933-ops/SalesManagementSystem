cmake_minimum_required(VERSION 3.19)
project(SalesManagementSystem VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Sql Charts PrintSupport)

set(PROJECT_SOURCES
    src/main.cpp
    src/core/Money.h
    src/core/Database.h
    src/core/Database.cpp
    src/core/AppSettings.h
    src/core/AppSettings.cpp
    src/services/ProductService.h
    src/services/ProductService.cpp
    src/services/CustomerService.h
    src/services/CustomerService.cpp
    src/services/InventoryService.h
    src/services/InventoryService.cpp
    src/services/SalesService.h
    src/services/SalesService.cpp
    src/services/ReportService.h
    src/services/ReportService.cpp
    src/services/DocumentService.h
    src/services/DocumentService.cpp
    src/ui/Theme.h
    src/ui/UiUtil.h
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/DashboardPage.h
    src/ui/DashboardPage.cpp
    src/ui/ProductsPage.h
    src/ui/ProductsPage.cpp
    src/ui/SalesPage.h
    src/ui/SalesPage.cpp
    src/ui/CustomersPage.h
    src/ui/CustomersPage.cpp
    src/ui/InventoryPage.h
    src/ui/InventoryPage.cpp
    src/ui/ReportsPage.h
    src/ui/ReportsPage.cpp
)

qt_add_executable(SalesManagementSystem WIN32 ${PROJECT_SOURCES})
target_include_directories(SalesManagementSystem PRIVATE src)
target_link_libraries(SalesManagementSystem PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Sql Qt6::Charts Qt6::PrintSupport)

if(MSVC)
    target_compile_options(SalesManagementSystem PRIVATE /utf-8 /W4)
endif()
