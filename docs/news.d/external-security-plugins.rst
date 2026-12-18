.. news-prs: 5262 5368

.. news-start-section: Additions
- DDS Security plugins can now be loaded from shared libraries, so a custom implementation of one security interface can be combined with the built-in implementations of the others.
  See :ref:`run_time_configuration--security-plugin-options`.

  - :cfg:sec:`security_plugin` sections declare plugin libraries, and :cfg:sec:`security` sections select the plugin for each security interface.
  - :cfg:prop:`[common]DCPSGlobalSecurityConfig` selects a process-wide security configuration, like :cfg:prop:`[common]DCPSGlobalTransportConfig`.
  - Plugins implement OpenDDS's DDS Security 1.1-based C++ interfaces, which aren't a stable ABI across OpenDDS releases.

.. news-end-section
