# SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>
#
# SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

# The app classes are compiled into the alpaka executable rather than a library, so a test has to
# compile the sources it exercises itself.
macro(add_alpaka_test _source)
    set(_test ${_source})
    get_filename_component(_name ${_source} NAME_WE)
    add_executable(${_name} ${_test} ${ARGN} ${_name}.h)
    add_test(NAME ${_name} COMMAND ${_name})
    ecm_mark_as_test(${_name})
    target_link_libraries(${_name} Qt::Test KF6::Wallet KF6::ConfigCore)
    target_include_directories(${_name} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/..
        ${CMAKE_BINARY_DIR}/src/apps
    )
endmacro()

# alpaka_debug.cpp carries the ALPAKA_LOG definition that SecretStore.cpp logs through.
add_alpaka_test(secretstoretest.cpp ../SecretStore.cpp ${CMAKE_BINARY_DIR}/src/apps/alpaka_debug.cpp)