cmake_minimum_required(VERSION 3.16)
project(GarmentOMS LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # writes build/compile_commands.json for VS Code

# ---------- Libraries downloaded at configure time (header-only) ----------
include(FetchContent)

# cpp-httplib: the HTTP server
FetchContent_Declare(httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG        v0.18.3
    GIT_SHALLOW    TRUE)

# nlohmann/json: reading config.json and request/response JSON
FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

FetchContent_MakeAvailable(httplib json)

# ---------- Libraries installed on the computer ----------
# MySQL client library
if(WIN32)
    # Windows: use the include/ and lib/ folders that come with MySQL Server.
    # Finds the newest "C:/Program Files/MySQL/MySQL Server X.Y" unless MYSQL_DIR is given.
    if(NOT MYSQL_DIR)
        file(GLOB MYSQL_DIRS "C:/Program Files/MySQL/MySQL Server *")
        list(SORT MYSQL_DIRS)
        list(REVERSE MYSQL_DIRS)
        list(GET MYSQL_DIRS 0 MYSQL_DIR)
    endif()
    message(STATUS "Using MySQL from: ${MYSQL_DIR}")
    set(MYSQL_INCLUDE_DIR "${MYSQL_DIR}/include")
    find_library(MYSQL_LIB NAMES libmysql HINTS "${MYSQL_DIR}/lib" REQUIRED)
else()
    # Mac / Linux: ask mysql_config where MySQL is
    find_program(MYSQL_CONFIG mysql_config REQUIRED)
    execute_process(COMMAND ${MYSQL_CONFIG} --variable=pkgincludedir
                    OUTPUT_VARIABLE MYSQL_INCLUDE_DIR OUTPUT_STRIP_TRAILING_WHITESPACE)
    execute_process(COMMAND ${MYSQL_CONFIG} --variable=pkglibdir
                    OUTPUT_VARIABLE MYSQL_LIB_DIR OUTPUT_STRIP_TRAILING_WHITESPACE)
    find_library(MYSQL_LIB NAMES mysqlclient HINTS ${MYSQL_LIB_DIR} REQUIRED)
endif()

# OpenSSL: used to hash passwords
if(APPLE AND NOT OPENSSL_ROOT_DIR)
    set(OPENSSL_ROOT_DIR /opt/homebrew/opt/openssl@3)
endif()
find_package(OpenSSL REQUIRED)

# libcurl: sends emails over SMTP (comes with macOS; on Windows install it with vcpkg)
find_package(CURL REQUIRED)

# ---------- Our program ----------
add_executable(garmentoms
    ../main.cpp
    ../core/Config.cpp
    ../core/Database.cpp
    ../core/Security.cpp
    ../core/Email.cpp
    ../auth/UserRepository.cpp
    ../auth/SessionRepository.cpp
    ../auth/PendingRegistrationRepository.cpp
    ../auth/PasswordResetRepository.cpp
    ../auth/AuthService.cpp
    ../auth/AuthController.cpp
    ../orders/InquiryRepository.cpp
    ../orders/QuotationRepository.cpp
    ../orders/PurchaseOrderRepository.cpp
    ../orders/SampleRepository.cpp
    ../orders/SampleService.cpp
    ../orders/Pricing.cpp
    ../orders/OrderMaterialsRepository.cpp
    ../orders/OrderMaterialsService.cpp
    ../orders/ShipmentRepository.cpp
    ../orders/ShipmentService.cpp
    ../orders/InvoiceRepository.cpp
    ../orders/InvoiceService.cpp
    ../buyer/BuyerRepository.cpp
    ../buyer/BuyerService.cpp
    ../buyer/BuyerController.cpp
    ../merchandiser/MerchandiserService.cpp
    ../merchandiser/MerchandiserController.cpp
    ../grading/InspectionRepository.cpp
    ../grading/InspectionService.cpp
    ../grading/InspectionController.cpp
    ../production/ProductionRepository.cpp
    ../production/ProductionService.cpp
    ../production/ProductionController.cpp
    ../orders/OrderDesignService.cpp
    ../orders/OrderDesignController.cpp
    ../store/StoreRepository.cpp
    ../store/StoreService.cpp
    ../store/PurchaseRepository.cpp
    ../store/PurchaseService.cpp
    ../store/StoreController.cpp
    ../shop/ShopRepository.cpp
    ../shop/ShopService.cpp
    ../shop/CheckoutRepository.cpp
    ../shop/CheckoutService.cpp
    ../shop/FulfilmentService.cpp
    ../shop/ShopController.cpp
    ../notifications/NotificationRepository.cpp
    ../notifications/NotificationService.cpp
    ../notifications/NotificationController.cpp
    ../admin/AdminRepository.cpp
    ../admin/AdminService.cpp
    ../admin/AdminController.cpp
    ../dashboard/DashboardRepository.cpp
    ../dashboard/DashboardService.cpp
    ../dashboard/DashboardController.cpp
    ../orders/DeadlineService.cpp

    # design patterns
    ../observer/SurplusShop.cpp
    ../observer/UserEmailObserver.cpp
    ../strategy/ExportStrategy.cpp
    ../strategy/SurplusShopStrategy.cpp
    ../strategy/ProductRouter.cpp
    ../factory_singleton/DashboardFactoryRegistry.cpp
    ../factory_singleton/MerchandiserDashboard.cpp
    ../factory_singleton/StoreOfficerDashboard.cpp
    ../factory_singleton/ProductionDashboard.cpp
    ../factory_singleton/QcDashboard.cpp
)

target_include_directories(garmentoms PRIVATE ${CMAKE_SOURCE_DIR}/.. ${MYSQL_INCLUDE_DIR})
target_link_libraries(garmentoms PRIVATE
    httplib::httplib
    nlohmann_json::nlohmann_json
    ${MYSQL_LIB}
    OpenSSL::Crypto
    CURL::libcurl)

# ---------- Windows only ----------
if(WIN32)
    # NOMINMAX: stop windows.h from breaking std::min / std::max.
    # /utf-8: our source files are UTF-8 (some messages contain characters like "–").
    target_compile_definitions(garmentoms PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    if(MSVC)
        target_compile_options(garmentoms PRIVATE /utf-8)
        # _HAS_STD_BYTE=0: with "using namespace std", std::byte would clash with the Windows headers' byte
        target_compile_definitions(garmentoms PRIVATE _HAS_STD_BYTE=0)
    endif()
    # libmysql.dll needs OpenSSL's libssl too; linking it makes vcpkg copy
    # both OpenSSL DLLs next to garmentoms.exe
    target_link_libraries(garmentoms PRIVATE OpenSSL::SSL)
    # The program needs libmysql.dll next to garmentoms.exe to start
    add_custom_command(TARGET garmentoms POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${MYSQL_DIR}/lib/libmysql.dll" $<TARGET_FILE_DIR:garmentoms>)
endif()
