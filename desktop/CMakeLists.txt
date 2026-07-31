# install the .desktop and rc files in the correct place

configure_file(io.github.psychedelicshayna.spectacular.desktop.cmake ${CMAKE_CURRENT_BINARY_DIR}/io.github.psychedelicshayna.spectacular.desktop)
install(
    PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/io.github.psychedelicshayna.spectacular.desktop
    DESTINATION ${KDE_INSTALL_APPDIR}
)

install( DIRECTORY DESTINATION "${KDE_INSTALL_FULL_DATAROOTDIR}/kglobalaccel" )
install(
    CODE "execute_process(COMMAND \"${CMAKE_COMMAND}\" -E create_symlink \"${KDE_INSTALL_FULL_APPDIR}/io.github.psychedelicshayna.spectacular.desktop\" \"\$ENV{DESTDIR}${KDE_INSTALL_FULL_DATAROOTDIR}/kglobalaccel/io.github.psychedelicshayna.spectacular.desktop\")"
)

install(
    FILES spectacular.notifyrc
    DESTINATION ${KDE_INSTALL_KNOTIFYRCDIR}
)

install(
    FILES io.github.psychedelicshayna.spectacular.appdata.xml
    DESTINATION ${KDE_INSTALL_METAINFODIR}
)
