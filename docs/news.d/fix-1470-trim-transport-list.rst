.. news-prs: 5293

.. news-start-section: Fixes
- Fixed :ghissue:`whitespace around the elements of comma-separated config values <1470>` being treated as part of each element.
  For example, ``transports=net1, net2`` in a ``[config/…]`` section now finds ``net2`` instead of failing with "The inst ( net2) in [config/…] section is undefined."

.. news-end-section
