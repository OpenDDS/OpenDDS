.. news-prs: 5217

.. news-start-section: Additions
- Added ``OpenDDS::XTypes::dynamic_data_from_json``, ``dynamic_data_from_json_file``, and ``dynamic_data_to_json`` in :ghfile:`dds/DCPS/XTypes/DynamicDataJson.h` to read and write ``DynamicData`` as JSON.

  - These are considered experimental, so they might change in future releases.
  - They're only available when OpenDDS is built with RapidJSON.
  - ``float128`` values are written as a big-endian IEEE 754 binary128 hex string.

- Implemented ``DynamicData::equals``, which wasn't supported before.

.. news-end-section
