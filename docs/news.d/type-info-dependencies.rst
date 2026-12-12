.. news-prs: none

.. news-start-section: Fixes
- Endpoint discovery now includes the number of dependent types and up to 32 dependent type identifiers in each endpoint's ``TypeInformation``.
  Peers can then get all the ``TypeObject``\s of a topic type with one TypeLookup request.
- TypeLookup replies sent to other participants are now ignored with a debug-level log message instead of a warning and an error.
.. news-end-section
