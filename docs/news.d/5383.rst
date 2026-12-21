.. news-prs: none

.. news-start-section: Fixes
- Fixed :ref:`opendds_idl` ordering the types of a recursive type's strongly connected component by member IDs instead of member names, as DDS-XTypes requires.
  This changes the ``TypeIdentifier``\s of a recursive type if a struct or union in the cycle has two or more anonymous sequence, array, or map members in the cycle, and sorting their names gives a different order than sorting their member IDs as decimal strings.
  Such types don't match the same types built with earlier releases.
- Fixed :ref:`opendds_idl` giving a name to an anonymous array in the complete ``TypeObject`` of a recursive type.
  This only changes the complete ``TypeIdentifier`` of such types, so matching with earlier releases is unaffected.
.. news-end-section
