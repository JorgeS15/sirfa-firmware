# fetch_library(name owner/repository commit) downloads a library the first time and
# sets name_SOURCE_DIR.
include(FetchContent)

function(fetch_library name repository commit)
    # SOURCE_SUBDIR points nowhere: only the files are wanted, not their build.
    FetchContent_Declare(${name}
        GIT_REPOSITORY https://github.com/${repository}.git
        GIT_TAG ${commit}
        GIT_SUBMODULES ""
        SOURCE_SUBDIR none)
    FetchContent_MakeAvailable(${name})
    set(${name}_SOURCE_DIR "${${name}_SOURCE_DIR}" PARENT_SCOPE)
endfunction()
