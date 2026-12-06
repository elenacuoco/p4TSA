cmake_minimum_required(VERSION 3.28...3.31)
project(py4tsa LANGUAGES CXX)

# The version is written once, in pyproject.toml; tsaVersion() and
# py4tsa.__version__ return it.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/pyproject.toml" P4TSA_VERSION_LINE
     REGEX "^version = \"" LIMIT_COUNT 1)
string(REGEX REPLACE "^version = \"([^\"]+)\".*$" "\\1" P4TSA_VERSION "${P4TSA_VERSION_LINE}")
if(NOT P4TSA_VERSION)
  message(FATAL_ERROR "No version = \"...\" line in pyproject.toml")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_CURRENT_SOURCE_DIR}/pyproject.toml")
message(STATUS "py4tsa ${P4TSA_VERSION}")

# ---------------------------------------------------------------------------
# Packaging build for p4TSA / py4TSA
#
# Unlike the original build (which produced a separate libp4TSA.so and then
# dynamically linked the py4tsa extension against it), this build compiles all
# core C++ sources DIRECTLY into the py4tsa extension module. The result is a
# single self-contained .so that only needs the *external* shared libraries
# (GSL, FFTW3, FrameL) at runtime -- no hunting for libp4TSA.so, no RPATH pain.
# ---------------------------------------------------------------------------

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# --- pybind11 (provided by scikit-build-core / conda) ----------------------
find_package(pybind11 CONFIG REQUIRED)

# --- GSL (standard CMake module: gives GSL::gsl and GSL::gslcblas) ----------
find_package(GSL REQUIRED)

# --- FFTW3: no reliable CMake config across distros -> find_library ---------
find_library(FFTW3_LIB fftw3 REQUIRED)     # double precision, the only one used

# --- FrameL / libframel (conda-forge: framel / libframel) ------------------
# Used when installed; built from source otherwise.
find_path(FRAMEL_INCLUDE_DIR NAMES FrameL.h)
find_library(FRAMEL_LIB NAMES framel frame)

if(FRAMEL_INCLUDE_DIR AND FRAMEL_LIB)
  message(STATUS "FrameL: using ${FRAMEL_LIB}")
  set(FRAMEL_VENDORED FALSE)
else()
  message(STATUS "FrameL: not found on the system, building it from source")
  include(FetchContent)

  # Only the shared library: FrameL also builds bindings, packaging and
  # examples, each guarded by one of these.
  set(ENABLE_C ON CACHE BOOL "" FORCE)
  set(ENABLE_MATLAB OFF CACHE BOOL "" FORCE)
  set(ENABLE_PYTHON OFF CACHE BOOL "" FORCE)
  set(ENABLE_PACKAGING OFF CACHE BOOL "" FORCE)
  set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

  # The commit of the tag 8.50.2: a tag can be moved, a commit cannot.
  FetchContent_Declare(framel
    GIT_REPOSITORY https://git.ligo.org/virgo/virgoapp/Fr.git
    GIT_TAG        ab4b99d1a2ec87e2bc54a1f4f93cac039e86e193
    EXCLUDE_FROM_ALL              # its install() rules stay out of the wheel
  )
  FetchContent_MakeAvailable(framel)

  # framel keeps its include directory PRIVATE, so name it here.
  set(FRAMEL_INCLUDE_DIR "${framel_SOURCE_DIR}/src")
  set(FRAMEL_LIB framel)
  set(FRAMEL_VENDORED TRUE)
endif()

# --- Boost (HEADER-ONLY: only Boost.uBLAS + boost/config.hpp are used) ------
# We deliberately use find_path instead of find_package(Boost): the dependency
# is header-only, so there is nothing to link, and this avoids the FindBoost /
# CMP0167 policy churn in recent CMake. conda-forge: libboost-headers.
find_path(BOOST_INCLUDE_DIR NAMES boost/numeric/ublas/matrix.hpp REQUIRED)
if(NOT BOOST_INCLUDE_DIR)
  message(FATAL_ERROR "Boost headers not found. Install libboost-headers "
                      "(conda install -c conda-forge libboost-headers) or system libboost-dev.")
endif()

# --- Cereal (HEADER-ONLY serialization, replaces the old vendored
# `eternity` XML persistence framework as of 2026-08-03 -- see
# CerealPersistence.hpp) -- same find_path pattern as Boost above.
# conda-forge: cereal.
find_path(CEREAL_INCLUDE_DIR NAMES cereal/cereal.hpp REQUIRED)
if(NOT CEREAL_INCLUDE_DIR)
  message(FATAL_ERROR "Cereal headers not found. Install cereal "
                      "(conda install -c conda-forge cereal) or system libcereal-dev.")
endif()

# --- core C++ sources ------------------------------------------------------
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

# --- the single extension module -------------------------------------------
pybind11_add_module(py4tsa
  ${CMAKE_CURRENT_SOURCE_DIR}/python-wrapper/py4tsa.cpp
  ${CORE_SOURCES}
)

# PathLattice and RowSigma give results equal bit for bit to their definition
# (the order and the precision of every operation are part of it): no fused
# multiply-add where the definition has a product and a sum.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  set_source_files_properties(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PathLattice.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/RowSigma.cpp
    PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()

set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/src/tsaUtilityFunctions.cpp
             APPEND PROPERTY COMPILE_DEFINITIONS P4TSA_VERSION="${P4TSA_VERSION}")

target_include_directories(py4tsa PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${FRAMEL_INCLUDE_DIR}
  ${BOOST_INCLUDE_DIR}
  ${CEREAL_INCLUDE_DIR}
)

target_link_libraries(py4tsa PRIVATE
  GSL::gsl
  GSL::gslcblas
  ${FFTW3_LIB}
  ${FRAMEL_LIB}
)

# scikit-build-core installs into the wheel root; conda into site-packages.
install(TARGETS py4tsa LIBRARY DESTINATION .)

if(FRAMEL_VENDORED)
  # A FrameL built here is on no loader path, so it ships in py4tsa.libs/
  # (the directory auditwheel gives the other libraries of the wheel) and is
  # found relative to the extension.
  set_target_properties(py4tsa PROPERTIES INSTALL_RPATH "$ORIGIN/py4tsa.libs")
  # The SONAME file alone: a wheel is a zip and keeps no symlinks.
  install(FILES $<TARGET_FILE:framel>
          DESTINATION py4tsa.libs
          RENAME $<TARGET_SONAME_FILE_NAME:framel>)
endif()
