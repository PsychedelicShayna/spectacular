# documentation

KDOCTOOLS_CREATE_HANDBOOK(
    index.docbook
        INSTALL_DESTINATION ${KDE_INSTALL_DOCBUNDLEDIR}/en
        SUBDIR spectacular
)

KDOCTOOLS_CREATE_MANPAGE(
    man-spectacular.1.docbook 1
    INSTALL_DESTINATION
    ${KDE_INSTALL_MANDIR}
)
