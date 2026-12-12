.. news-prs: 5212
.. news-start-section: Additions
.. news-start-section: RtpsRelay
- When security is enabled, the RtpsRelay can cache a client's partitions and use them in its later sessions to forward the client's messages before the client finishes discovery with the relay.
  :option:`RtpsRelay -CertificateIdPattern` selects the clients whose partitions are cached.
  :option:`RtpsRelay -SynchronizeAsyncDiscoveryCache`, :option:`RtpsRelay -AsyncDiscoveryCacheTimeout`, :option:`RtpsRelay -AsyncDiscoveryRemoteCacheTimeout`, and :option:`RtpsRelay -LogAsyncDiscovery` configure the cache.
.. news-end-section
.. news-end-section
