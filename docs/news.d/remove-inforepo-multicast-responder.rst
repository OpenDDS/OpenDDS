.. news-prs: 5333

.. news-start-section: Removals
- Removed the DCPS Information Repository's undocumented multicast discovery responder, which was enabled by the ``MulticastDiscoveryEnabled`` environment variable.

  - It never replied to requests, and a valid request could crash the ``DCPSInfoRepo``.
  - The ``OpenDDSFederationPort`` environment variable, which set the responder's port, is no longer used.
  - Thanks to Zhongwan Lin (@LinZheX) for discovering this.

.. news-end-section
