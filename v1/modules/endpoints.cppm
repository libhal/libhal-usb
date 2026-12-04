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

export module hal.usb:endpoints;

import std;

import hal;

// TODO(#79): Add doxygen docs to USB APIs
namespace hal::usb::inline v1 {

export void write(control_endpoint& p_endpoint,
                  mem::scatter_span<hal::byte const> p_data_out,
                  time_duration p_time_limit)
{
  p_endpoint.write(p_data_out, p_time_limit);
}

export void write_and_flush(control_endpoint& p_endpoint,
                            mem::scatter_span<hal::byte const> p_data_out,
                            time_duration p_time_limit)
{
  p_endpoint.write(p_data_out, p_time_limit);
  p_endpoint.write({}, p_time_limit);
}

export void write(control_endpoint& p_endpoint,
                  std::span<hal::byte const> p_data_out,
                  time_duration p_time_limit)
{
  p_endpoint.write(mem::scatter_span<hal::byte const>{ p_data_out },
                   p_time_limit);
}

export void write_and_flush(control_endpoint& p_endpoint,
                            std::span<hal::byte const> p_data_out,
                            time_duration p_time_limit)
{
  p_endpoint.write(mem::scatter_span<hal::byte const>{ p_data_out },
                   p_time_limit);
  p_endpoint.write({}, p_time_limit);
}

export void write(in_endpoint& p_endpoint,
                  mem::scatter_span<hal::byte const> p_data_out,
                  time_duration p_time_limit)
{
  p_endpoint.write(p_data_out, p_time_limit);
}

export void write_and_flush(in_endpoint& p_endpoint,
                            mem::scatter_span<hal::byte const> p_data_out,
                            time_duration p_time_limit)
{
  p_endpoint.write(p_data_out, p_time_limit);
  p_endpoint.write({}, p_time_limit);
}

export void write(in_endpoint& p_endpoint,
                  std::span<hal::byte const> p_data_out,
                  time_duration p_time_limit)
{
  p_endpoint.write(mem::scatter_span<hal::byte const>{ p_data_out },
                   p_time_limit);
}

export void write_and_flush(in_endpoint& p_endpoint,
                            std::span<hal::byte const> p_data_out,
                            time_duration p_time_limit)
{
  p_endpoint.write(mem::scatter_span<hal::byte const>{ p_data_out },
                   p_time_limit);
  p_endpoint.write({}, p_time_limit);
}

export void write(in_endpoint& p_endpoint,
                  time_duration p_time_limit,
                  mem::spanable auto... p_data_out)
{
  mem::scatter_array<hal::byte const, sizeof...(p_data_out)> const data{
    p_data_out...
  };
  p_endpoint.write(data, p_time_limit);
}

export void write_and_flush(in_endpoint& p_endpoint,
                            time_duration p_time_limit,
                            mem::spanable auto... p_data_out)
{
  mem::scatter_array<hal::byte const, sizeof...(p_data_out)> const data{
    p_data_out...
  };
  p_endpoint.write(data, p_time_limit);
  p_endpoint.write({}, p_time_limit);
}

export hal::usize read(out_endpoint& p_endpoint,
                       mem::scatter_span<hal::byte> p_data_in)
{
  return p_endpoint.read(p_data_in);
}

export hal::usize read(out_endpoint& p_endpoint, std::span<hal::byte> p_data_in)
{
  return p_endpoint.read(mem::scatter_span<hal::byte>{ p_data_in });
}

export hal::usize read(control_endpoint& p_endpoint,
                       mem::scatter_span<hal::byte> p_data_in)
{
  return p_endpoint.read(p_data_in);
}

export hal::usize read(control_endpoint& p_endpoint,
                       std::span<hal::byte> p_data_in)
{
  return p_endpoint.read(mem::scatter_span<hal::byte>{ p_data_in });
}

}  // namespace hal::usb::inline v1
