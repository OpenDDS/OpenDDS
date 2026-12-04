.. news-prs: 5313

.. news-start-section: Security
- Fixed unchecked allocations when deserializing ``TypeObject`` bound and union label sequences, where a small malformed discovery parameter could cause a multi-gigabyte allocation.
.. news-end-section

.. news-start-section: Fixes
- Fixed ``serialized_size_bound()`` being too small for ``@final`` types with ``@optional`` members or bounded maps, and for XCDR2 arrays and sequences of non-primitive elements under ``--default-extensibility final``.
  Writing such a sample could fail.
- A ``DataWriter`` now preallocates sample buffers only for types whose serialized size bound is at most 64 KiB; samples of types with larger bounds are allocated by their actual size, like unbounded types.
  Before, a large bound reserved that many bytes per buffer up front, and a failed preallocation could crash.
- Fixed ``DynamicData`` key comparison treating array and sequence keys of structs or unions as equal, which merged their instances.
.. news-end-section

.. news-start-section: Additions
- Appendable and mutable structs and unions now report a finite ``serialized_size_bound()`` and ``key_only_serialized_size_bound()`` when their contents are bounded.
  This lets a ``DataWriter`` for such a topic use its preallocated sample buffers instead of always allocating from the heap.
- Sequences can now be used as ``@key`` fields, directly or in a nested key struct, including sequences of structs and unions.
  A union element contributes only its discriminator.
  Unlike an array, a sequence key is treated as a single key value, since its length isn't known at compile time.
.. news-end-section
