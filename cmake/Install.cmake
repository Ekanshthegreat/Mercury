include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/Mercury")
set_target_properties(mercury_engine PROPERTIES EXPORT_NAME engine)
install(TARGETS mercury_engine EXPORT MercuryTargets
    INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(DIRECTORY engine DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    FILES_MATCHING PATTERN "*.hpp")
install(EXPORT MercuryTargets NAMESPACE Mercury:: DESTINATION "${package_dir}")

configure_package_config_file(cmake/MercuryConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/MercuryConfig.cmake"
    INSTALL_DESTINATION "${package_dir}")
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/MercuryConfigVersion.cmake"
    COMPATIBILITY ExactVersion)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/MercuryConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/MercuryConfigVersion.cmake"
    DESTINATION "${package_dir}")
