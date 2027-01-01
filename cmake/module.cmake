####
# Module.cmake:
#
# This cmake file contains the functions needed to compile a module for F prime. This
# includes code for generating Enums, Serializables, Ports, Components, and Topologies.
#
# These are used as the building blocks of F prime items. This includes deployments,
# tools, and individual components.
####
include_guard()
include(target/target)
include(implementation)
include(target/ut) # For FPRIME__INTERNAL_UT_TARGET variable
include(utilities)
include(fprime-util)
set(FPRIME__INTERNAL_BASE_CONTROL_SETS "HEADERS" "SOURCES" "DEPENDS" "EXCLUDE_FROM_ALL" "AUTOCODER_INPUTS" "REQUIRES_IMPLEMENTATIONS" "LINK_DEPENDS" "LINKS" CACHE INTERNAL "Base set of control directives for module registration" FORCE)

set(FPRIME__INTERNAL_EMPTY_CPP "${FPRIME_FRAMEWORK_PATH}/cmake/empty.cpp" CACHE INTERNAL "Empty cpp file to attach to targets before autocoding" FORCE)
set(FPRIME_UNIVERSE_TARGET "universe" CACHE STRING "Target building every registered F Prime module (see FPRIME_EXCLUDE_LIBRARIES_FROM_ALL)" FORCE)
mark_as_advanced(FPRIME_UNIVERSE_TARGET)

####
# Function `fprime__internal_add_build_target`:
#
# Processes the module arguments and set variables, then adds a build target with target properties set.
#
# Target properties set:
# - SOURCES: source files (C++ build)
# - LINK_LIBRARIES: link dependencies (C++ build) 
# - SUPPLIED_HEADERS: headers (for code counting)
# - SUPPLIED_SOURCES: original SOURCES before autocoding attached
# - SUPPLIED_DEPENDENCIES: original link dependencies before autocoding attached
# - AUTOCODER_INPUTS: input source file list for autocoding
# - FPRIME_TYPE: set to ${BUILD_TARGET_TYPE_STRING}
#
# This function sets "INTERNAL_MODULE_NAME" in PARENT_SCOPE to pass-back module name for target
# registration. It also sets "INTERNAL_*" for each of the extra control directives for processing in the
# calling scope.
#
# - **BUILD_TARGET_TYPE_STRING:** "Library", "Executable", "Deployment", and "Unit Test".
# - **EXTRA_CONTROL_DIRECTIVES:** extra CMake `add_*` arguments (e.g. INTERFACE for interface libraries)
####
function(fprime__internal_add_build_target BUILD_TARGET_TYPE_STRING EXTRA_CONTROL_DIRECTIVES)
    fprime__process_module_setup("${BUILD_TARGET_TYPE_STRING}" "${EXTRA_CONTROL_DIRECTIVES}" ${ARGN})
    fprime__internal_add_build_target_helper("${INTERNAL_MODULE_NAME}" "${BUILD_TARGET_TYPE_STRING}" "${INTERNAL_SOURCES}"
                                             "${INTERNAL_AUTOCODER_INPUTS}" "${INTERNAL_HEADERS}" "${INTERNAL_DEPENDS}"
                                             "${INTERNAL_REQUIRES_IMPLEMENTATIONS}"
                                             "${INTERNAL_CHOOSES_IMPLEMENTATIONS}" "${INTERNAL_CMAKE_ADD_OPTIONS}"
                                             "${INTERNAL_LINK_DEPENDS}")
    set(INTERNAL_MODULE_NAME "${INTERNAL_MODULE_NAME}" PARENT_SCOPE)
    foreach(DIRECTIVE IN LISTS EXTRA_CONTROL_DIRECTIVES FPRIME__INTERNAL_BASE_CONTROL_SETS)
        if (DEFINED "INTERNAL_${DIRECTIVE}")
            set("INTERNAL_${DIRECTIVE}" "${INTERNAL_${DIRECTIVE}}" PARENT_SCOPE)
        endif()
    endforeach()
endfunction()

####
# Macro `fprime__internal_close_control_set`:
#
# Finalizes the active control word (CURRENT_LIST_NAME) once its arguments have ended. Zero-argument flags that
# received no value become TRUE; list directives that received no values are an error.
####
macro(fprime__internal_close_control_set)
    if (DEFINED CURRENT_LIST_NAME AND NOT DEFINED "LIST_${CURRENT_LIST_NAME}")
        if (CURRENT_LIST_NAME IN_LIST FPRIME_FLAG_CONTROL_SETS)
            set("LIST_${CURRENT_LIST_NAME}" TRUE)
        else()
            fprime_cmake_fatal_error("${CURRENT_LIST_NAME} supplied without values in call to register_fprime_*")
        endif()
    endif()
endmacro()

####
# Function `fprime__process_module_setup`:
#
# This function is used to process the module setup. It takes a list of arguments and sorts them into
# SOURCES, HEADERS, and DEPENDS. It also sets the module name based on the first argument or the
# FPRIME_CURRENT_MODULE variable. If neither is provided, it will throw an error.
#
# It handles the backwards compatibility with the old structure where users set SOURCE_FILES, MOD_DEPS,
# etc. variables.
#
# - **FPRIME_MODULE_TYPE**: fprime type of module
# - **ADDITIONAL_CONTROL_SETS**: additional control directives to support (e.g. INTERFACE for libraries)
# - **ARGN**: list of arguments to process.
####
function(fprime__process_module_setup FPRIME_MODULE_TYPE ADDITIONAL_CONTROL_SETS)
    # Initial setup
    set(INPUT_ARGUMENTS ${ARGN})
    list(GET INPUT_ARGUMENTS 0 FIRST_ARGUMENT)
    list(LENGTH INPUT_ARGUMENTS INPUT_COUNT)

    # List of control words, file-based control words, and CMAKE control words from (add_library and add_executable)
    set(FPRIME_CONTROL_SETS)
    set(CONTROL_SETS ${FPRIME__INTERNAL_BASE_CONTROL_SETS} ${ADDITIONAL_CONTROL_SETS})
    set(FILE_CONTROL_SETS "HEADERS" "SOURCES" "AUTOCODER_INPUTS" "LINK_DEPENDS" "LINKS")
    set(FPRIME_CMAKE_ADD_OPTIONS "WIN32" "MACOSX_BUNDLE" "OBJECT" "INTERFACE" "IMPORTED" "ALIAS" "GLOBAL"
        "STATIC" "SHARED" "MODULE" "EXCLUDE_FROM_ALL")
    set(FPRIME_FLAG_CONTROL_SETS ${FPRIME_CMAKE_ADD_OPTIONS} "GLOBAL_IMPLICIT_DEPENDENCY" "BASE_CONFIG" "UT_AUTO_HELPERS"
        "INCLUDE_GTEST")
    # Set module name as passed in, then defaulting to FPRIME_CURRENT_MODULE
    if (${INPUT_COUNT} GREATER 0 AND NOT FIRST_ARGUMENT IN_LIST CONTROL_SETS)
        list(POP_FRONT INPUT_ARGUMENTS MODULE_NAME)
    elseif(DEFINED FPRIME_CURRENT_MODULE AND FPRIME_MODULE_TYPE STREQUAL "Unit Test")
        set(MODULE_NAME ${FPRIME_CURRENT_MODULE}_${FPRIME__INTERNAL_UT_TARGET})
    elseif(DEFINED FPRIME_CURRENT_MODULE)
        set(MODULE_NAME ${FPRIME_CURRENT_MODULE})
    else()
        fprime_cmake_fatal_error("FPRIME_CURRENT_MODULE not defined. Please supply name to: register_fprime_module(<module name>)")
    endif()
    list(LENGTH INPUT_ARGUMENTS INPUT_COUNT)

    # Support the old structure where SOURCE_FILES and MOD_DEPS were set to specify module lists
    if (INPUT_COUNT EQUAL 0 AND NOT DEFINED SOURCE_FILES AND NOT FPRIME_MODULE_TYPE STREQUAL "Unit Test")
        fprime_cmake_fatal_error("Must supply SOURCES to register_fprime_*")
    elseif (INPUT_COUNT EQUAL 0 AND NOT DEFINED UT_SOURCE_FILES AND FPRIME_MODULE_TYPE STREQUAL "Unit Test")
        fprime_cmake_fatal_error("Must supply SOURCES to register_fprime_ut")
    elseif (INPUT_COUNT EQUAL 0 AND FPRIME_MODULE_TYPE STREQUAL "Unit Test" AND DEFINED UT_SOURCE_FILES)
        # Support old-style passing
        if (UT_AUTO_HELPERS)
            set(LIST_UT_AUTO_HELPERS TRUE)
        endif()
        # C/CPP/ASM files end with "c", "cpp", "cc", "cxx", "S", "asm". SOURCES are C/CPP/ASM matching SOURCE_FILES and
        # AUTOCODER_INPUTS are non-matching SOURCE_FILES.
        sort_buildable_from_non_buildable_sources(LIST_SOURCES LIST_AUTOCODER_INPUTS "${UT_SOURCE_FILES}")
        set(LIST_HEADERS "${UT_HEADER_FILES}")
        resolve_dependencies(MOD_DEPS_RESOLVED ${UT_MOD_DEPS})
        set(LIST_DEPENDS "${MOD_DEPS_RESOLVED}")
        # Historically, the current module was added automatically to the UT dependencies 
        if (TARGET "${FPRIME_CURRENT_MODULE}")
            # Ensure the current module build target is linkable
            get_target_property(CURRENT_TARGET_TYPE "${FPRIME_CURRENT_MODULE}" TYPE)
            if (CURRENT_TARGET_TYPE MATCHES "[A-Z]*_LIBRARY")
                list(APPEND LIST_DEPENDS "${FPRIME_CURRENT_MODULE}")
            endif()
        endif()
    elseif (INPUT_COUNT EQUAL 0 AND DEFINED SOURCE_FILES)
        # C/CPP/ASM files end with "c", "cpp", "cc", "cxx", "S", "asm". SOURCES are C/CPP/ASM matching SOURCE_FILES and
        # AUTOCODER_INPUTS are non-matching SOURCE_FILES.
        sort_buildable_from_non_buildable_sources(LIST_SOURCES LIST_AUTOCODER_INPUTS "${SOURCE_FILES}")
        set(LIST_HEADERS "${HEADER_FILES}")
        resolve_dependencies(MOD_DEPS_RESOLVED ${MOD_DEPS})
        set(LIST_DEPENDS "${MOD_DEPS_RESOLVED}")
    # Check other definitions
    elseif (DEFINED SOURCE_FILES)
        fprime_cmake_fatal_error("Cannot both set SOURCE_FILES and supply source list to register_fprime_module")
    elseif (DEFINED MOD_DEPS)
        fprime_cmake_fatal_error("Cannot both set MOD_DEPS and supply a dependency list to register_fprime_module")
    elseif (DEFINED HEADER_FILES)
        fprime_cmake_fatal_error("Cannot both set HEADER_FILES and supply a header list to register_fprime_module")
    elseif (DEFINED UT_SOURCE_FILES)
        fprime_cmake_fatal_error("Cannot both set UT_SOURCE_FILES and supply a source list to register_fprime_ut")
    elseif (DEFINED UT_MOD_DEPS)
        fprime_cmake_fatal_error("Cannot both set UT_MOD_DEPS and supply a dependency list to register_fprime_ut")
    elseif (DEFINED UT_AUTO_HELPERS)
        fprime_cmake_fatal_error("Cannot both set UT_AUTO_HELPERS and supply use new-style register_fprime_ut")
    endif()
    unset(CURRENT_LIST_NAME)
    # Control words already seen in this call, used to detect a directive supplied twice
    set(SEEN_CONTROL_SETS "")
    # Process all arguments and fill in the module sources
    foreach (ARGUMENT IN LISTS INPUT_ARGUMENTS)
        # EXISTS only defined for resolved absolute paths
        set(RESOLVED_ARGUMENT "${ARGUMENT}")
        resolve_path_variables(RESOLVED_ARGUMENT)
        # If the argument is one of our control tokens, and it was already seen, this means the user has specified
        # the argument twice. This is likely an error.
        if (ARGUMENT IN_LIST CONTROL_SETS AND ARGUMENT IN_LIST SEEN_CONTROL_SETS)
            fprime_cmake_fatal_error("${ARGUMENT} supplied multiple times in call to register_fprime_*")
        # Now update the current list and define the backing store for it. This will allow us to capture arguments
        # between this and other control words.
        elseif(ARGUMENT IN_LIST CONTROL_SETS)
            list(APPEND SEEN_CONTROL_SETS "${ARGUMENT}")
            fprime__internal_close_control_set()
            set(CURRENT_LIST_NAME "${ARGUMENT}")
            set("LIST_${CURRENT_LIST_NAME}")
        # Check that file types' files exist
        elseif(DEFINED CURRENT_LIST_NAME AND CURRENT_LIST_NAME IN_LIST FILE_CONTROL_SETS AND NOT EXISTS "${RESOLVED_ARGUMENT}")
            fprime_cmake_fatal_error("${ARGUMENT} does not exist but was specified as a ${CURRENT_LIST_NAME}")
        elseif(DEFINED CURRENT_LIST_NAME AND CURRENT_LIST_NAME STREQUAL "LINKS" AND IS_DIRECTORY "${RESOLVED_ARGUMENT}")
            fprime_cmake_fatal_error("${ARGUMENT} is a directory but was specified as a ${CURRENT_LIST_NAME}")
        # Add in an element to the active control list
        elseif(DEFINED CURRENT_LIST_NAME)
            list(APPEND "LIST_${CURRENT_LIST_NAME}" "${ARGUMENT}")
        # Handle arguments supplied before any control word
        else()
            string(REPLACE ";" " " CONTROL_SETS_STRING "${CONTROL_SETS}")
            fprime_cmake_fatal_error("One of ${CONTROL_SETS_STRING} must be specified before list elements: ${ARGUMENT}")
        endif()
    endforeach()
    fprime__internal_close_control_set()
    # Deprecated: a DEPENDS entry holding a path separator cannot be a target name. When it names an existing
    # file it is still resolved, as it was before LINKS existed.
    set(LIST_DEPENDS_FILES)
    foreach (DEPENDENCY IN LISTS LIST_DEPENDS)
        get_filename_component(DEPENDENCY_PATH "${DEPENDENCY}" ABSOLUTE)
        if (DEPENDENCY MATCHES "[/\\\\]" AND EXISTS "${DEPENDENCY_PATH}" AND NOT IS_DIRECTORY "${DEPENDENCY_PATH}")
            message(DEPRECATION "${DEPENDENCY} is a file specified as a DEPENDS. Library files should be specified as LINKS.")
            list(REMOVE_ITEM LIST_DEPENDS "${DEPENDENCY}")
            list(APPEND LIST_DEPENDS_FILES "${DEPENDENCY}")
        endif()
    endforeach()
    resolve_path_variables(LIST_DEPENDS_FILES)
    list(APPEND LIST_DEPENDS ${LIST_DEPENDS_FILES})
    # LINKS are library files: resolve them to absolute paths and link them with the other dependencies
    if (DEFINED LIST_LINKS)
        resolve_path_variables(LIST_LINKS)
        list(APPEND LIST_DEPENDS ${LIST_LINKS})
    endif()
    # Update caller scope with the new variables
    set(INTERNAL_CMAKE_ADD_OPTIONS)
    set(INTERNAL_MODULE_NAME "${MODULE_NAME}" PARENT_SCOPE)
    foreach(CONTROL_SET IN LISTS CONTROL_SETS)
        # Roll-up CMake options into a single list INTERNAL_CMAKE_OPTIONS when the option is defined and TRUE
        if (CONTROL_SET IN_LIST FPRIME_CMAKE_ADD_OPTIONS AND DEFINED "LIST_${CONTROL_SET}" AND "${LIST_${CONTROL_SET}}")
            list(APPEND INTERNAL_CMAKE_ADD_OPTIONS "${CONTROL_SET}")
        # Otherwise define listed argument in parent scope only when they were defined within this file. This will
        # unused control words to be undefined lists in parent scope distinguishing them from empty words.
        elseif (DEFINED "LIST_${CONTROL_SET}")
            # FPP, Python, and other non-native (virtualized) tooling deal in absolute resolved paths. This is a
            # function of how the virtual machines underpinning these technologies work.
            #
            # Thus to make life easier on tool developers, we automatically resolve all paths as part of the interface
            # ensuring that this step is not required on each tool integration.
            #
            # DEPENDS holds target names and linker items, not paths: it is used as written so that a name shared
            # with a local file is not turned into that file's path.
            if (NOT CONTROL_SET STREQUAL "DEPENDS")
                resolve_path_variables(LIST_${CONTROL_SET})
            endif()
            set(INTERNAL_${CONTROL_SET} "${LIST_${CONTROL_SET}}" PARENT_SCOPE)
        endif()
    endforeach(CONTROL_SET IN LISTS CONTROL_SETS)
    # Set rolled-up CMAKE_ADD_OPTIONS
    set(INTERNAL_CMAKE_ADD_OPTIONS "${INTERNAL_CMAKE_ADD_OPTIONS}" PARENT_SCOPE)
    clear_historical_variables(PARENT_SCOPE)
endfunction()

####
# Function `fprime__internal_mark_exclusion`:
#
# Excludes a newly registered target from `all` when it belongs to included code (the framework or a library) and
# `FPRIME_EXCLUDE_LIBRARIES_FROM_ALL` is in effect. This is the same EXCLUDE_FROM_ALL a module sets through its register
# call or inherits from a directory added with EXCLUDE_FROM_ALL: the target builds when named or depended upon, and
# through `universe` (see `fprime__internal_setup_universe_target`).
#
# - **TARGET_NAME:** name of the registered target
####
function(fprime__internal_mark_exclusion TARGET_NAME)
    get_property(FPRIME__INTERNAL_EXCLUDING GLOBAL PROPERTY FPRIME_EXCLUDING_INCLUDED_CODE)
    if (FPRIME__INTERNAL_INCLUDED_CODE AND FPRIME__INTERNAL_EXCLUDING)
        set_target_properties("${TARGET_NAME}" PROPERTIES EXCLUDE_FROM_ALL TRUE)
    endif()
endfunction(fprime__internal_mark_exclusion)

####
# Function `fprime__internal_setup_universe_target`:
#
# Creates the `universe` target (name: FPRIME_UNIVERSE_TARGET) depending on every module registered through the F Prime
# API (the FPRIME_MODULES global property), excluded from `all` or not. Runs once, deferred to the end of the top-level
# directory's configuration so that every module is known; builds the whole build system.
####
function(fprime__internal_setup_universe_target)
    if (TARGET "${FPRIME_UNIVERSE_TARGET}")
        return()
    endif()
    add_custom_target("${FPRIME_UNIVERSE_TARGET}")
    get_property(FPRIME__INTERNAL_ALL_MODULES GLOBAL PROPERTY FPRIME_MODULES)
    foreach (FPRIME__INTERNAL_MODULE IN LISTS FPRIME__INTERNAL_ALL_MODULES)
        get_target_property(FPRIME__INTERNAL_TARGET_TYPE "${FPRIME__INTERNAL_MODULE}" TYPE)
        if (NOT FPRIME__INTERNAL_TARGET_TYPE STREQUAL "INTERFACE_LIBRARY")
            add_dependencies("${FPRIME_UNIVERSE_TARGET}" "${FPRIME__INTERNAL_MODULE}")
        endif()
    endforeach()
endfunction(fprime__internal_setup_universe_target)

####
# Function `fprime__internal_add_build_target_helper`:
#
# Helper to add the target and set target properties.
#
# Target properties set:
# - SOURCES: source files (C++ build)
# - LINK_LIBRARIES: link dependencies (C++ build) 
# - SUPPLIED_HEADERS: headers (for code counting)
# - SUPPLIED_SOURCES: original SOURCES before autocoding attached
# - SUPPLIED_DEPENDENCIES: original link dependencies before autocoding attached
# - AUTOCODER_INPUTS: input source file list for autocoding
# - FPRIME_TYPE: set to ${BUILD_TARGET_TYPE_STRING}
#
# - **BUILD_TARGET_TYPE_STRING:** "Library", "Executable", "Deployment", and "Unit Test".
# - **FPRIME_CMAKE_ADD_OPTIONS:** extra CMake `add_*` options (e.g. INTERFACE for interface libraries)
####
function(fprime__internal_add_build_target_helper TARGET_NAME TYPE SOURCES AUTOCODER_INPUTS HEADERS DEPENDENCIES REQUIRES_IMPLEMENTATIONS CHOOSES_IMPLEMENTATIONS FPRIME_CMAKE_ADD_OPTIONS)
    # Historical status message for posterity...and to prevent panic amongst users
    fprime_cmake_status("Adding ${TYPE}: ${TARGET_NAME}")
    # Remap F Prime target type to CMake targe type
    if (INTERFACE IN_LIST FPRIME_CMAKE_ADD_OPTIONS AND SOURCES)
        fprime_cmake_fatal_error("INTERFACE libraries cannot have SOURCES")
    elseif (TYPE STREQUAL "Executable" OR TYPE STREQUAL "Deployment" OR TYPE STREQUAL "Unit Test")
        add_executable("${TARGET_NAME}" ${FPRIME_CMAKE_ADD_OPTIONS} "${SOURCES}")
        fprime_target_implementations("${TARGET_NAME}" ${CHOOSES_IMPLEMENTATIONS})
    elseif(TYPE STREQUAL "Library")
        add_library("${TARGET_NAME}" ${FPRIME_CMAKE_ADD_OPTIONS} ${SOURCES})
    else()
        fprime_cmake_fatal_error("Cannot register compilation target of type ${TYPE}")
    endif()
    if (TYPE STREQUAL "Unit Test" AND INTERNAL_UT_AUTO_HELPERS)
        set_target_properties("${TARGET_NAME}" PROPERTIES 
            FPRIME_UT_AUTO_HELPERS TRUE
        )
    endif()
    if (DEFINED INTERNAL_TESTED_MODULE)
        set_target_properties("${TARGET_NAME}" PROPERTIES 
            FPRIME_TESTED_MODULE "${INTERNAL_TESTED_MODULE}"
        )
    endif()
    if (NOT FPRIME_IS_SUB_BUILD)
        fprime__internal_mark_exclusion("${TARGET_NAME}")
    endif()
    fprime_util_metadata_add_build_target("${TARGET_NAME}")
    # TODO: this is needed because sub-builds still attempt register targets, but without the build target to add back in the
    #       autocoding output. Thus empty must be substituted. Would it be possible to force the library to be an INTERFACE
    #       instead?  Or only add empty on sub-builds?
    target_sources("${TARGET_NAME}" PRIVATE "${FPRIME__INTERNAL_EMPTY_CPP}")

    # Add the link libraries safely in both real and INTERFACE libraries
    fprime_target_dependencies("${TARGET_NAME}" PUBLIC ${DEPENDENCIES} ${REQUIRED_IMPLEMENTATIONS})

    # Carry the flags required to build F Prime code. This is deliberately not a
    # fprime_target_dependencies call: the flags are a usage requirement, not a module, and have no
    # place in the FPRIME_DEPENDENCIES list that deployments recurse to build their link lines.
    # Append to the link properties directly (as the autocoder does for detected dependencies): a
    # target_link_libraries call here would commit every registered target to the keyword
    # signature, breaking projects that link their own modules with the plain signature.
    get_target_property(FPRIME__INTERNAL_TARGET_TYPE "${TARGET_NAME}" TYPE)
    if (NOT FPRIME__INTERNAL_TARGET_TYPE STREQUAL "INTERFACE_LIBRARY")
        append_list_property("${FPRIME_REQUIRED_FLAGS_TARGET}" TARGET "${TARGET_NAME}" PROPERTY LINK_LIBRARIES)
    endif()
    append_list_property("${FPRIME_REQUIRED_FLAGS_TARGET}" TARGET "${TARGET_NAME}" PROPERTY INTERFACE_LINK_LIBRARIES)

    # Set extra link dependencies when supplied
    set(EXTRA_LINK_DEPENDS "${ARGV9}")
    if (EXTRA_LINK_DEPENDS)
        set_target_properties("${TARGET_NAME}" PROPERTIES LINK_DEPENDS "${EXTRA_LINK_DEPENDS}")
    endif()

    # Set F Prime target properties
    set_target_properties("${TARGET_NAME}"
        PROPERTIES
            SUPPLIED_HEADERS "${HEADERS}"
            SUPPLIED_SOURCES "${SOURCES}"
            SUPPLIED_DEPENDENCIES "${DEPENDENCIES}"
            SUPPLIED_AUTOCODER_INPUTS "${AUTOCODER_INPUTS}"
            AUTOCODER_INPUTS "${AUTOCODER_INPUTS}"
            FPRIME_TYPE "${TYPE}"
            FPRIME_REQUIRES_IMPLEMENTATIONS "${REQUIRES_IMPLEMENTATIONS}"
    )

    # Set F Prime system-wide properties
    set_property(GLOBAL PROPERTY MODULE_DETECTION TRUE)
    set_property(GLOBAL APPEND PROPERTY FPRIME_MODULES "${TARGET_NAME}")
    fprime_cmake_ASSERT("Target (${TARGET_NAME}) not defined" TARGET "${TARGET_NAME}")

    # Add required implementations to the target
    if (REQUIRES_IMPLEMENTATIONS)
        fprime_cmake_status("Adding required implementations of ${REQUIRES_IMPLEMENTATIONS}")
        append_list_property("${REQUIRES_IMPLEMENTATIONS}" GLOBAL PROPERTY FPRIME_REQUIRED_IMPLEMENTATIONS)
    endif()      
endfunction()
