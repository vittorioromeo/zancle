# define the zancle-main target (Windows only)
zancle_add_library(Main STATIC SOURCES ${PROJECT_SOURCE_DIR}/src/Zancle/Main/MainWin32.cpp)

# don't use -s suffix for zancle-main
set_target_properties(zancle-main PROPERTIES
                      DEBUG_POSTFIX -d
                      RELEASE_POSTFIX ""
                      MINSIZEREL_POSTFIX ""
                      RELWITHDEBINFO_POSTFIX "")
