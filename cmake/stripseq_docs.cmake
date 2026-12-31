# The C++ of a markdown document, as a file that a test includes. What the
# reader copies is then what the tests compile and run, and there is no second
# copy of it to keep in step.
#
# The file has two halves, as stripseq_spdx_check.cmake does. Included from a
# CMakeLists.txt, it defines stripseq_compile_docs(). Run in script mode, it is
# the extractor:
#
#   cmake -DDOC=docs/FEATURES.md -DOUT=features.inc -P cmake/stripseq_docs.cmake
#
# A block in a document mixes what belongs at file scope, such as a sequence,
# with statements such as seq.play(now()). So each block is split into chunks,
# at a blank line followed by a line that is not indented. A chunk that opens
# like a declaration or a function goes to file scope as it stands. The rest of
# the block becomes the body of a function named after the heading above it: the
# statements under "### Two halves converging" are run_two_halves_converging(),
# and those of a second block under that heading run_two_halves_converging_2().
#
# All blocks of a document share one scope, in the order they appear, so a block
# may use what an earlier one defines and nothing else. A name used before it is
# introduced does not compile, and nor does one defined twice.
#
# A block under "## On Zephyr" needs Zephyr's headers, and is compiled only
# there, by tests/docs_on_zephyr.
#
# Everything is done with string(FIND) and string(SUBSTRING), never with lists.
# A CMake list is a string split at semicolons, and every line of C++ has one,
# so the source text must never pass through a list operation.

if(CMAKE_SCRIPT_MODE_FILE)
    # A script run with -P inherits no policies from the project, so without
    # this an older CMake applies its oldest behavior -- under which
    # while(TRUE) is false and the loop below never runs.
    cmake_minimum_required(VERSION 3.21)

    foreach(_var DOC OUT)
        if(NOT DEFINED ${_var})
            message(FATAL_ERROR "docs: -D${_var}=<path> is required")
        endif()
    endforeach()

    file(REAL_PATH "${DOC}" DOC)
    file(READ "${DOC}" _doc)
    # So that a heading or a block on the first line follows a newline too.
    string(PREPEND _doc "\n")

    # The number of the line that the text after _text starts on, in a document
    # whose own first line follows the newline prepended above.
    function(line_after _text _result)
        string(REGEX REPLACE "[^\n]" "" _newlines "${_text}")
        string(LENGTH "${_newlines}" _line)
        set(${_result} ${_line} PARENT_SCOPE)
    endfunction()

    # The text of the last heading of one level in _text, or "".
    function(last_heading _text _marks _result)
        set(_heading "")
        string(FIND "${_text}" "\n${_marks} " _at REVERSE)
        if(NOT _at EQUAL -1)
            string(LENGTH "\n${_marks} " _skip)
            math(EXPR _from "${_at} + ${_skip}")
            string(SUBSTRING "${_text}" ${_from} -1 _heading)
            string(REGEX REPLACE "\n.*" "" _heading "${_heading}")
        endif()
        set(${_result} "${_heading}" PARENT_SCOPE)
        set(${_result}_at ${_at} PARENT_SCOPE)
    endfunction()

    set(_open "\n```cpp\n")
    set(_close "\n```")
    string(LENGTH "${_open}" _open_len)
    set(_sep "@@chunk@@")
    string(LENGTH "${_sep}" _sep_len)

    set(_out "/* Written by cmake/stripseq_docs.cmake from ${DOC}. */\n")
    set(_blocks 0)
    set(_from 0)
    while(TRUE)
        string(SUBSTRING "${_doc}" ${_from} -1 _rest)
        string(FIND "${_rest}" "${_open}" _at)
        if(_at EQUAL -1)
            break()
        endif()
        math(EXPR _blocks "${_blocks} + 1")
        math(EXPR _start "${_from} + ${_at} + ${_open_len}")
        string(SUBSTRING "${_doc}" 0 ${_start} _before)
        line_after("${_before}" _line)

        string(SUBSTRING "${_doc}" ${_start} -1 _rest)
        string(FIND "${_rest}" "${_close}" _stop)
        if(_stop EQUAL -1)
            message(FATAL_ERROR "${DOC}:${_line}: this cpp block has no end")
        endif()
        string(SUBSTRING "${_rest}" 0 ${_stop} _block)
        math(EXPR _from "${_start} + ${_stop}")

        # The nearest heading, of either level, names the block's function.
        last_heading("${_before}" "##" _section)
        last_heading("${_before}" "###" _heading)
        if(_heading_at LESS _section_at)
            set(_heading "${_section}")
        endif()
        string(TOLOWER "${_heading}" _name)
        string(REGEX REPLACE "[^a-z0-9]+" "_" _name "run_${_name}")
        string(REGEX REPLACE "_$" "" _name "${_name}")
        if(DEFINED _count_${_name})
            math(EXPR _count_${_name} "${_count_${_name}} + 1")
            string(APPEND _name "_${_count_${_name}}")
        else()
            set(_count_${_name} 1)
        endif()

        # The newlines stay, so that the chunks keep their line numbers.
        string(REGEX REPLACE "\n[ \t]*\n([^ \t\n}])" "\n\n${_sep}\\1" _block "${_block}")
        set(_file_scope "")
        set(_statements "")
        while(NOT _block STREQUAL "")
            string(FIND "${_block}" "${_sep}" _cut)
            if(_cut EQUAL -1)
                set(_chunk "${_block}")
                set(_block "")
            else()
                string(SUBSTRING "${_block}" 0 ${_cut} _chunk)
                math(EXPR _cut "${_cut} + ${_sep_len}")
                string(SUBSTRING "${_block}" ${_cut} -1 _block)
            endif()

            # A compiler then reports an error at its line in the document.
            set(_placed "#line ${_line} \"${DOC}\"\n${_chunk}\n")
            line_after("${_chunk}" _lines)
            math(EXPR _line "${_line} + ${_lines}")

            # What it opens with, past any comment above it: a word that only a
            # declaration starts with, or a return type, a name and parameters.
            string(REGEX REPLACE "^(//[^\n]*\n)+" "" _code "${_chunk}")
            if(_code MATCHES "^(#|(using|static|constexpr|inline|constinit|struct|template) )"
               OR _code MATCHES "^[A-Za-z_][A-Za-z0-9_:<>*& ]* [A-Za-z_][A-Za-z0-9_]*\\([^\n]*\\) {")
                string(APPEND _file_scope "${_placed}")
            else()
                string(APPEND _statements "${_placed}")
            endif()
        endwhile()

        if(NOT _statements STREQUAL "")
            string(APPEND _file_scope "static void ${_name}() {\n${_statements}}\n")
        endif()
        if(_section STREQUAL "On Zephyr")
            set(_file_scope "#ifdef __ZEPHYR__\n${_file_scope}#endif\n")
        endif()
        string(APPEND _out "\n${_file_scope}")
    endwhile()

    # A document reorganized so that nothing matches would otherwise pass.
    if(_blocks EQUAL 0)
        message(FATAL_ERROR "${DOC}: no cpp blocks to compile")
    endif()
    file(WRITE "${OUT}" "${_out}")
    return()
endif()

# Captured here: inside the function, CMAKE_CURRENT_LIST_FILE is the caller's.
set(_stripseq_docs_file ${CMAKE_CURRENT_LIST_FILE})

#   stripseq_compile_docs(tests/docs.cpp README.md docs/FEATURES.md)
#
# Writes the code of each document to <name>.inc in the build tree, before the
# source that includes it compiles and again whenever the document changes. The
# paths are relative to this repository. Call it in the directory that builds
# the source, since a source property reaches no further.
function(stripseq_compile_docs source)
    set(_root ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/..)
    set(_dir ${CMAKE_CURRENT_BINARY_DIR}/docs)
    file(MAKE_DIRECTORY ${_dir})
    set(_incs "")
    foreach(_doc IN LISTS ARGN)
        get_filename_component(_name ${_doc} NAME_WE)
        string(TOLOWER ${_name} _name)
        set(_inc ${_dir}/${_name}.inc)
        add_custom_command(OUTPUT ${_inc}
            COMMAND ${CMAKE_COMMAND} -DDOC=${_root}/${_doc} -DOUT=${_inc}
                    -P ${_stripseq_docs_file}
            DEPENDS ${_root}/${_doc} ${_stripseq_docs_file}
            VERBATIM)
        list(APPEND _incs ${_inc})
    endforeach()

    # A document may show a function without calling it, or a result without
    # using it. Every other warning applies to what a reader will copy.
    set_source_files_properties(${_root}/${source} PROPERTIES
        OBJECT_DEPENDS "${_incs}"
        INCLUDE_DIRECTORIES ${_dir}
        COMPILE_OPTIONS "-Wno-unused-function;-Wno-unused-variable;-Wno-unused-const-variable")
endfunction()
