.. news-prs: 5217 5375

.. news-start-section: Additions
- Added ``OpenDDS::XTypes::dynamic_data_from_json``, ``dynamic_data_from_json_file``, and ``dynamic_data_to_json`` in :ghfile:`dds/DCPS/XTypes/DynamicDataJson.h` to read and write ``DynamicData`` as JSON.

  - These are considered experimental, so they might change in future releases.
  - They're only available when OpenDDS is built with RapidJSON.
  - ``float128`` values are written as a hex string of the little-endian IEEE 754 binary128 bytes, which is what the OMG dds-xtypes interoperability test data uses.
    DDS-JSON 1.0 calls for a base64 string but doesn't say what it encodes, so this representation might change in a future release.

- Implemented ``DynamicData::equals``, which wasn't supported before.

.. news-end-section
