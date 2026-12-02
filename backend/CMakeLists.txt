cmake_minimum_required(VERSION 3.28)

set(CMAKE_CXX_STANDARD 23)

#if using directly, copy the following files into this directory:
# -conanfile.py
# -CMakePresets.json
# -CMakeUserPresets.json

cmake_path(GET CMAKE_CURRENT_SOURCE_DIR PARENT_PATH PARENT_DIR)
set(CMAKE_PROJECT_TOP_LEVEL_INCLUDES "${PARENT_DIR}/conan_provider.cmake")

set(fittrack_SHARED_SRC "${PARENT_DIR}/shared")

message("Building Backend!")

project(
        fittrack_backend
        LANGUAGES CXX
        VERSION 0.1.0
)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

aux_source_directory(src/models MODEL_SRC)
aux_source_directory(src/controllers CONTROLLER_SRC)

add_executable(fittrack_backend
        src/backend.cpp

        ../shared/src/Structs/User.cpp
        ../shared/src/Structs/User.h

        ../shared/src/Enums.h

        src/Util/RequestLogger.cpp
        src/Util/RequestLogger.h

        src/Util/JsonUtil.cpp
        src/Util/JsonUtil.h

        src/Util/JsonUtil.cpp
        src/Util/JsonUtil.h

        src/Api/User/UserApiChangeOrganization.cpp
        src/Api/User/UserApiCurrentUser.cpp
        src/Api/User/UserApiDelete.cpp
        src/Api/User/UserApiChangeUsername.cpp
        src/Api/User/UserApiChangeType.cpp
        src/Api/User/UserApiUpdate.cpp
        src/Api/User/UserApiChangePassword.cpp
        src/Api/User/UserApiChangeOrganization.cpp
        src/Api/User/UserApiLogin.cpp
        src/Api/User/UserApiRegister.cpp
        src/Api/User/UserApiLogout.cpp
        src/Api/User/UserApiUtil.cpp

        src/Api/User/UserApi.hpp

        src/Api/EquipmentApi.cpp
        src/Api/EquipmentApi.hpp
        src/Api/Workout/WorkoutApi.cpp
        src/Api/Workout/WorkoutApi.hpp
        src/Workout/WorkoutGenerator.cpp
        src/Workout/WorkoutGenerator.h
        src/Workout/EquipmentInUse.cpp
        src/Workout/EquipmentInUse.h
        src/Util/HttpUtils.cpp
        src/Util/HttpUtils.h

        ../shared/src/Structs/Equipment.cpp
        ../shared/src/Structs/Equipment.h
        ../shared/src/Util.cpp
        ../shared/src/Util.h
        src/Util/DataTypeUtil.cpp
        src/Util/DataTypeUtil.h

        ${MODEL_SRC}
        ${CONTROLLER_SRC}
        ../shared/src/Structs/Exercise.h
)

find_package(libpqxx)
find_package(Drogon)
target_link_libraries(fittrack_backend
        PRIVATE
        Drogon::Drogon
)

set_target_properties(
        fittrack_backend
        PROPERTIES VERIFY_INTERFACE_HEADER_SETS ${PROJECT_IS_TOP_LEVEL}
)

if(fittrack_BUILD_BACKEND_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
