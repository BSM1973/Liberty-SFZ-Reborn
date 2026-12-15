function(reborn_add_factory_content)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(REBORN_FACTORY_DIR "${PROJECT_SOURCE_DIR}/Examples" CACHE PATH "Private directory containing the factory SFZ files and sample assets")
  set(REBORN_FACTORY_ENTRIES "" CACHE STRING "Factory entries, as a semicolon-separated list of SFZ paths relative to REBORN_FACTORY_DIR")
  set(entries "${REBORN_FACTORY_ENTRIES}")
  if(NOT entries)
    if(REBORN_FACTORY_DIR STREQUAL "${PROJECT_SOURCE_DIR}/Examples")
      set(entries GlassKeys.sfz Alternance.sfz Articulations.sfz Boucles.sfz)
    else()
      message(FATAL_ERROR "Specify REBORN_FACTORY_ENTRIES for your private factory directory")
    endif()
  endif()
  get_filename_component(root "${REBORN_FACTORY_DIR}" ABSOLUTE BASE_DIR "${PROJECT_SOURCE_DIR}")
  set(REBORN_FACTORY_ENTRIES "${entries}" PARENT_SCOPE)
  set(REBORN_FACTORY_DIR "${root}" PARENT_SCOPE)
  set(tools "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
  set(out "${CMAKE_CURRENT_BINARY_DIR}/factory-content")
  file(MAKE_DIRECTORY "${out}")
  string(REPLACE ";" "\n" entry_text "${entries}")
  file(CONFIGURE OUTPUT "${out}/entries.txt" CONTENT "@entry_text@\n" @ONLY NEWLINE_STYLE UNIX)
  file(CONFIGURE OUTPUT "${out}/source-root.txt" CONTENT "@root@\n" @ONLY)
  add_executable(RebornInspectFactory "${tools}/InspectFactoryBank.cpp")
  target_link_libraries(RebornInspectFactory PRIVATE Threads::Threads)
  if(MSVC)
    target_compile_options(RebornInspectFactory PRIVATE /utf-8 /bigobj)
  endif()
  # DEPFILE tracks only mappings and audio selected by the author. A private
  # project can keep other productions and exports alongside the chosen banks.
  add_custom_command(OUTPUT "${out}/factory.zip"
    COMMAND "${Python3_EXECUTABLE}" "${tools}/pack_factory.py"
      "$<TARGET_FILE:RebornInspectFactory>" "${root}" "${out}/entries.txt" "${out}/factory.zip"
    DEPENDS RebornInspectFactory "${tools}/pack_factory.py" "${out}/entries.txt" "${out}/source-root.txt"
    DEPFILE "${out}/factory.d" VERBATIM)
  add_custom_target(RebornFactoryArchive DEPENDS "${out}/factory.zip")
  juce_add_binary_data(RebornFactoryContent NAMESPACE FactoryData HEADER_NAME RebornFactoryData.h
    SOURCES "${out}/entries.txt" "${out}/factory.zip")
  add_dependencies(RebornFactoryContent RebornFactoryArchive)
endfunction()
