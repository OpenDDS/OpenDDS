.. news-prs: xcdr1-optional-member-header

.. news-start-section: Fixes
- Under XCDR1, ``@optional`` members of ``@final`` and ``@appendable`` types are now preceded by a member header, as the XTypes specification requires, instead of a boolean presence flag.
  This makes them interoperable with other implementations, but not with earlier versions of OpenDDS using XCDR1.
- Fixed XCDR1 sizes and reading after a nested ``@mutable`` type, which leaves the alignment origin at its last member header.
  When an 8-byte member followed one, the computed size could be too small, so writing could fail, the length in an enclosing ``@mutable`` member's header could be wrong, and the member was read from the wrong offset.
- Fixed generated code for ``@optional`` members of ``@final`` and ``@mutable`` types and for ``@optional`` ``octet`` members, which didn't compile.
.. news-end-section
