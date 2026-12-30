.. news-prs: 5319

.. news-start-section: Fixes
- Fixed the TypeLookup service sending an uninitialized reply when a request was addressed to a different instance name.
  Requesters could not match that reply to their request, so endpoints that needed a type lookup never matched.
- The TypeLookup service now answers requests whose instance name carries this participant's GUID prefix followed by any entity id, as Fast DDS sends.
  Requests naming the unknown (all zero) GUID are answered only by participants that have the requested types.
.. news-end-section
