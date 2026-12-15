.. news-prs: 5266

.. news-start-section: Fixes
- Fixed the shared memory transport losing samples when a peer wrote to it before it had a link to that peer (:ghissue:`5274`).
- Fixed a possible crash in the shared memory transport when a link was released while the transport was reading from it.
- The shared memory transport now orders its shared memory accesses correctly on weakly ordered CPUs.

.. news-end-section
