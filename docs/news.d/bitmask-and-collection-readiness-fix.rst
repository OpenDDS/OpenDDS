.. news-prs: 5308

.. news-start-section: Fixes
- Fixed ``TypeLookupService`` rejecting bitmask TypeObjects with no ``BitmaskTypeFlag`` set, which some DDS implementations send.
  As in DDS-XTypes 1.4, no flags now means appendable.
.. news-end-section
