.. news-prs: 0

.. news-start-section: Fixes
- A content filter or query condition that uses an ``@optional`` member no longer throws when a sample doesn't have that member.
  Such a sample doesn't match.
  Before, ``write`` threw the exception to the application, or the process receiving the sample was terminated.

.. news-end-section
