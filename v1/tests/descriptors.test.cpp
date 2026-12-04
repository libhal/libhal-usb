// Copyright 2026 Khalil Estell and the libhal contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//      http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <boost/ut.hpp>

import std;

import hal;
import hal.usb;
import test_util;

namespace {

struct test_bulk_in_endpoint : public hal::usb::bulk_in_endpoint
{
  hal::usb::endpoint_info m_info{ .size = 64,
                                  .number = 0x81,
                                  .stalled = false };

private:
  [[nodiscard]] hal::usb::endpoint_info driver_info() const override
  {
    return m_info;
  }

  void driver_stall(bool) override
  {
  }

  void driver_reset() override
  {
  }

  void driver_write(mem::scatter_span<hal::byte const>,
                    hal::time_duration) override
  {
  }
};

void interface_descriptor_test()
{
  using namespace boost::ut;

  "[success] generate_interface_descriptor"_test = []() {
    // Setup
    hal::usb::interface_descriptor_info const info{
      .interface_number = 2,
      .alternate_setting = 0,
      .num_endpoints = 3,
      .interface_class = hal::usb::class_code::cdc_data,
      .interface_subclass = 0x01,
      .interface_protocol = 0x02,
      .interface_string_index = 5,
    };

    // Exercise
    auto const descriptor = hal::usb::generate_interface_descriptor(info);

    // Verify
    expect(that % hal::usb::constants::interface_descriptor_size ==
           descriptor.size());
    expect(that % descriptor.size() == descriptor[0]);
    expect(that % 0x04 == descriptor[1]);  // b_descriptor_type == interface
    expect(that % 2 == descriptor[2]);     // b_interface_number
    expect(that % 0 == descriptor[3]);     // b_alternate_setting
    expect(that % 3 == descriptor[4]);     // b_num_endpoints
    expect(that % 0x0A == descriptor[5]);  // b_interface_class == cdc_data
    expect(that % 0x01 == descriptor[6]);  // b_interface_sub_class
    expect(that % 0x02 == descriptor[7]);  // b_interface_protocol
    expect(that % 5 == descriptor[8]);     // i_interface
  };
}

void endpoint_descriptor_test()
{
  using namespace boost::ut;

  "[success] generate_endpoint_descriptor"_test = []() {
    // Setup
    test_bulk_in_endpoint endpoint;

    // Exercise
    auto const descriptor =
      hal::usb::generate_endpoint_descriptor(endpoint, 10);

    // Verify
    expect(that % hal::usb::constants::endpoint_descriptor_size ==
           descriptor.size());
    expect(that % descriptor.size() == descriptor[0]);
    expect(that % 0x05 == descriptor[1]);  // b_descriptor_type == endpoint
    expect(that % 0x81 == descriptor[2]);  // b_endpoint_address
    expect(that % 0x02 == descriptor[3]);  // bm_attributes == bulk
    expect(that % 64 == descriptor[4]);    // w_max_packet_size low byte
    expect(that % 0 == descriptor[5]);     // w_max_packet_size high byte
    expect(that % 10 == descriptor[6]);    // b_interval
  };
}

}  // namespace

int main()
{
  interface_descriptor_test();
  endpoint_descriptor_test();
}
