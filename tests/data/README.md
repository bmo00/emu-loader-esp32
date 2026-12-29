# Test data

- `nvs-sample.bin`: an NVS partition of 24 KB made by ESP-IDF from `nvs-sample.csv`, read by
  `testNvsRead` (`tests/test_flash.cpp`) and by `tools/nvs_dump.py`. The value of `pairs` is 3000 bytes of
  0xAB (a blob over two pages). To make it again, with the Python of ESP-IDF:

      python "$IDF_PATH/components/nvs_flash/nvs_partition_generator/nvs_partition_gen.py" \
        generate nvs-sample.csv nvs-sample.bin 0x6000

  after putting `ab` 3000 times as the value of `pairs` in the CSV.
- `nvs-espectrum.bin`: the settings of an emulator, with the names ESPectrum uses, from
  `nvs-espectrum.csv`. Everything in it is made up: the addresses and the key of Bluetooth belong to
  no device. `testSettingsRoundTrip` saves it, puts the settings of another emulator in its place and
  recovers it. It is made in the same way, with `5a` 5000 times as the value of `palette`.
