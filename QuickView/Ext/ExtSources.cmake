# ============================================================================
# QuickView/Ext - optional UI extension layer (top bar + status bar).
#
# Kept self-contained so the only edit in the root CMakeLists.txt is:
#   include(QuickView/Ext/ExtSources.cmake)
#   list(APPEND QUICKVIEW_SOURCES ${QUICKVIEW_EXT_SOURCES})
#
# Deleting this folder + those two lines fully removes the feature.
# ============================================================================

set(QUICKVIEW_EXT_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/ExtConfig.cpp
    ${CMAKE_CURRENT_LIST_DIR}/ExtBars.cpp
    ${CMAKE_CURRENT_LIST_DIR}/ExtSettings.cpp
    ${CMAKE_CURRENT_LIST_DIR}/QuickViewExt.cpp
)
