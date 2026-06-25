add_library(ksystemstats_plugin_codex MODULE
    codexplugin.cpp
    codexquota.cpp
)

set(KSYSTEMSTATS_PLUGIN_INSTALL_DIR ${KDE_INSTALL_PLUGINDIR}/ksystemstats CACHE PATH "KSystemStats plugin install directory")

target_link_libraries(ksystemstats_plugin_codex
    Qt6::Core
    Qt6::Network
    KF6::CoreAddons
    KF6::I18n
    KF6::ConfigCore
    KSysGuard::SystemStats
)

ecm_qt_declare_logging_category(ksystemstats_plugin_codex
    HEADER debug.h
    IDENTIFIER KDE_AI_USAGE
    CATEGORY_NAME org.kde.ksystemstats.codex
    DESCRIPTION "KSystemStats Codex quota plugin"
)

install(TARGETS ksystemstats_plugin_codex DESTINATION ${KSYSTEMSTATS_PLUGIN_INSTALL_DIR})
