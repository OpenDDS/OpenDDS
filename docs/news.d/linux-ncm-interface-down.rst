.. news-prs: 5407

.. news-start-section: Fixes
- Fixed a participant started while its network interface was down (administratively, or without a carrier) never communicating once the interface came up: on Linux the interface's address was published while it was down, so bringing it up published nothing new.

.. news-end-section
