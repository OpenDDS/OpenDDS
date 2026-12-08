.. news-prs: 5334

.. news-start-section: Fixes
- Reduced the reassembly work the ``multicast`` transport does for each gap in received datagrams.
  Expired partially-received samples are now also discarded at that point.

  - Thanks to Zhongwan Lin (@LinZheX) for discovering this.

.. news-end-section
