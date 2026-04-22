# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "D:/Dev/DangadleDeps/sdl3_mixer-src")
  file(MAKE_DIRECTORY "D:/Dev/DangadleDeps/sdl3_mixer-src")
endif()
file(MAKE_DIRECTORY
  "D:/Dev/DangadleDeps/sdl3_mixer-build"
  "D:/Dev/DangadleDeps/sdl3_mixer-subbuild/sdl3_mixer-populate-prefix"
  "D:/Dev/DangadleDeps/sdl3_mixer-subbuild/sdl3_mixer-populate-prefix/tmp"
  "D:/Dev/DangadleDeps/sdl3_mixer-subbuild/sdl3_mixer-populate-prefix/src/sdl3_mixer-populate-stamp"
  "D:/Dev/DangadleDeps/sdl3_mixer-subbuild/sdl3_mixer-populate-prefix/src"
  "D:/Dev/DangadleDeps/sdl3_mixer-subbuild/sdl3_mixer-populate-prefix/src/sdl3_mixer-populate-stamp"
)

set(configSubDirs Debug)
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "D:/Dev/DangadleDeps/sdl3_mixer-subbuild/sdl3_mixer-populate-prefix/src/sdl3_mixer-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "D:/Dev/DangadleDeps/sdl3_mixer-subbuild/sdl3_mixer-populate-prefix/src/sdl3_mixer-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
