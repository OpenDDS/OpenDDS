.. news-prs: 5257

.. news-start-section: Fixes
- Fixed :cfg:prop:`[rtps_discovery]Ipv6SedpMulticastAddress` not being applied to SEDP, and :cfg:prop:`[rtps_discovery]SpdpSendAddrs` not accepting IPv6 addresses.
- The warning logged when falling back to a host's FQDN now names the settings that override it.

.. news-end-section

.. news-start-section: Documentation
- Documented how OpenDDS chooses network addresses, including FQDN fallback and IPv6, in :ref:`config-network-addresses`.
.. news-end-section
