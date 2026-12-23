.. news-prs: 5388

.. news-start-section: Fixes
- Fixed the shared memory transport losing samples when a peer wrote to it before it had a link to that peer (:ghissue:`5274`).
- Fixed a possible crash in the shared memory transport when a link was released while the transport was reading from it.
- The shared memory transport now orders its shared memory accesses correctly on weakly ordered CPUs.
- Fixed a shared memory transport reader resending its association message for as long as the link lasted when that message reached the writer before the writer was ready.
- The shared memory transport now removes its System V shared memory segments when the last process using them shuts down, instead of leaving them until reboot.

.. news-end-section
