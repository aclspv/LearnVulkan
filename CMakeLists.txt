# Copyright (C) 2026 dalmurii
# SPDX-License-Identifier: GPL-3.0-or-later
#
# This file is part of aclspv.
#
# aclspv is free software: you can redistribute it and/or modify it under the
# terms of the GNU General Public License as published by the Free Software
# Foundation, either version 3 of the License, or (at your option) any later
# version.
#
# aclspv is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License along
# with aclspv.  If not, see <https://www.gnu.org/licenses/>.

cmake_minimum_required(VERSION 3.10)
enable_testing()

project(assential::LearnVulkan VERSION 0)

set(ae2f_ProjRoot ${CMAKE_CURRENT_SOURCE_DIR} CACHE STRING "Tree root for project")
set(ae2f_BinRoot ${CMAKE_CURRENT_BINARY_DIR} CACHE STRING "Tree root for project")
set(ae2f_submod  .submod CACHE STRING "Relative path to submodule (subdirectory)")
set(ae2f_host "https://talkischeap.work.gd" CACHE STRING "Default git host for fetching.")

set(ae2f_CoreScript_Wh ${ae2f_ProjRoot}/${ae2f_submod}/ae2f/CoreScript)
if(NOT EXISTS ${ae2f_CoreScript_Wh})
	execute_process(
		COMMAND git clone ${ae2f_host}/ae2f/CoreScript
		${ae2f_CoreScript_Wh} --depth 1
		RESULT_VARIABLE ae2f_CoreScript_clone_result
		)
	if(ae2f_CoreScript_clone_result)
		message(FATAL_ERROR "failed to clone CoreScript into ${ae2f_CoreScript_Wh}: ${ae2f_CoreScript_clone_result}")
	endif()
else()
	# `ae2f_host` is the server URL: the checkout is what a working directory takes.
	execute_process(
		WORKING_DIRECTORY ${ae2f_CoreScript_Wh}
		COMMAND git pull
		RESULT_VARIABLE ae2f_CoreScript_pull_result
		)
	# a failed pull is not fatal: the existing checkout may be all this build
	# needs, and an offline configure should still work.
	if(ae2f_CoreScript_pull_result)
		message(WARNING "git pull in ${ae2f_CoreScript_Wh} failed (${ae2f_CoreScript_pull_result}); using the existing checkout")
	endif()
endif()

add_subdirectory(${ae2f_CoreScript_Wh} ${ae2f_BinRoot}/ae2f/CoreScript)

# ---------------------------------------------------------------------------
# aclspv::essential -- Apache-2.0 WITH LLVM-exception.
#
# This project is GPLv3. aclspv::essential keeps its own license; the LLVM
# exception is what makes linking it with GPLv3 code acceptable, so its
# notice is preserved verbatim alongside the GPLv3 text in LICENSE.
# ---------------------------------------------------------------------------
ae2f_CoreLibFetch(aclspv essential master)

find_package(Vulkan REQUIRED)
# find_package(glfw3)

if(NOT glfw3_FOUND)
	ae2f_CoreLibFetch_DNS(glfw glfw glfw master https://github.com/)
endif()

file(GLOB_RECURSE s ${PROJECT_SOURCE_DIR}/lib/*.c*)
add_library(LearnVulkan ${s})
target_link_libraries(LearnVulkan
	PUBLIC Vulkan::Vulkan
	PUBLIC aclspv::essential
	PUBLIC glfw
	)

target_include_directories(LearnVulkan
	PUBLIC ${PROJECT_SOURCE_DIR}/inc
	)

# https://stackoverflow.com/questions/7787823/cmake-how-to-get-the-name-of-all-subdirectories-of-a-directory
macro(SUBDIRLIST result curdir)
	file(GLOB children RELATIVE ${curdir} ${curdir}/*)
	set(dirlist "")
	foreach(child ${children})
		if(IS_DIRECTORY ${curdir}/${child})
			list(APPEND dirlist ${child})
		endif()
	endforeach()
	set(${result} ${dirlist})
endmacro()

SUBDIRLIST(list ${PROJECT_SOURCE_DIR}/list)

foreach(dir ${list})
	file(GLOB_RECURSE s ${PROJECT_SOURCE_DIR}/list/${dir}/*.c*)
	if(NOT s)
		continue()
	endif()

	message(STATUS "target ${dir}")
	add_executable(${dir} ${s})

	target_link_libraries(${dir}
		PRIVATE LearnVulkan
		)

	target_include_directories(${dir}
		PRIVATE ${PROJECT_SOURCE_DIR}/list/${dir}
		)

	target_compile_definitions(${dir} PRIVATE "_LearnVulkanPrefix=${PROJECT_SOURCE_DIR}/list/${dir}")
endforeach()
