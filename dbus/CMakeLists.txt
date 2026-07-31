# install the DBus service and interface files in the correct place
include(ECMGenerateDBusServiceFile)
include(ECMConfiguredInstall)

# Generate and install dbus-activated systemd service
ecm_install_configured_files(INPUT app-io.github.psychedelicshayna.spectacular.service.in DESTINATION ${KDE_INSTALL_SYSTEMDUSERUNITDIR})

ecm_generate_dbus_service_file(
   NAME io.github.psychedelicshayna.spectacular
   EXECUTABLE "${KDE_INSTALL_FULL_BINDIR}/spectacular --dbus"
   SYSTEMD_SERVICE app-io.github.psychedelicshayna.spectacular.service
   DESTINATION ${KDE_INSTALL_DBUSSERVICEDIR}
)

install(FILES io.github.psychedelicshayna.spectacular.xml DESTINATION ${KDE_INSTALL_DBUSINTERFACEDIR})
