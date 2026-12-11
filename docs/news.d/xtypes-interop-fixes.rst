.. news-prs: 5238 5283 5307

.. news-start-section: Fixes
- Fixed XTypes issues found by the OMG dds-xtypes interoperability tests.

  - Type assignability now honors ``ignore_sequence_bounds``, ``ignore_string_bounds``, and ``prevent_type_widening`` in ``TypeConsistencyEnforcementQosPolicy``, and checks that union default and case labels are compatible.
  - Reading ``DynamicData`` now applies ``@try_construct`` (``TRIM``, ``USE_DEFAULT``, and ``DISCARD``) to strings, sequences, and enums that are out of bounds or have unknown values.
  - With :option:`opendds_idl -Gxtypes-complete`, registering a type now records the complete-to-minimal ``TypeIdentifier`` mappings of its types, and TypeLookup ``getTypes`` replies include them.
    Recursive types have no mapping, and a warning names them.
  - *Backwards Compatibility Note*: Readers whose ``TypeConsistencyEnforcementQosPolicy`` sets ``ignore_sequence_bounds`` or ``ignore_string_bounds`` to false, or ``prevent_type_widening`` to true, now reject writers that violate those settings, which they matched before.
    With the default policy, which ignores bounds, the string, sequence, and map bounds of ``@key`` members are no longer checked, and ``@final`` unions no longer match if only one of them has a default member.

.. news-end-section
