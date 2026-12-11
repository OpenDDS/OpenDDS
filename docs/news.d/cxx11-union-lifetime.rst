.. news-prs: 5376

.. news-start-section: Fixes
- Fixed member lifetime in unions generated for the IDL-to-C++11 mapping:

  - The selected member is now value-initialized, so a default-constructed union no longer holds an indeterminate primitive value.
    Enum members start as the first enumerator, as they do in structs.
  - Setting a member from its own current value (for example ``u.val(u.val())``) no longer empties it.
  - The previously active member is no longer leaked when a member is set again, when ``_d()`` is used before a modifier, or when a union is assigned from one with the same member or no active member.
  - ``_d()`` with a value that selects a different member no longer leaves the union in an invalid state: the union switches to that member, which starts with its default value.
    Using the member's modifier is still the portable way to change members.

.. news-end-section
