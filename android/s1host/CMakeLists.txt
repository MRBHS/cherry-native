# 297 S1: the Switch 1 host of Peanuts Native 0.1.11-1 (source/s1/android/app/src/main/cpp, NX_GENERIC_HOST) as a CMake project of its own, built by s1.gradle
# (nxS1Host). Its targets have Cherry's names, so their outputs are renamed: libnxhost_s1.so, libnxlaunch_s1.so (DT_NEEDED libnxhost_s1.so), libnximport_s1.so
cmake_minimum_required(VERSION 3.22)
project(nx_s1 C CXX)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../s1/android/app/src/main/cpp peanuts)
foreach(t nxhost nxlaunch nxadreno hook_impl main_hook nximport)
  if(TARGET ${t})
    set_target_properties(${t} PROPERTIES OUTPUT_NAME ${t}_s1)
  endif()
endforeach()