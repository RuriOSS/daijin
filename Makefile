# Copyright 2024 RuriOSS
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
.PHONY: all build deb format
all: build
# Build daijin with Bazel.
build:
	bazel build //:daijin --compilation_mode=opt --linkopt=-s
# Build the Termux .deb package with Bazel.
deb:
	bazel build //:daijin-deb --compilation_mode=opt --linkopt=-s
# Format script.
format:
	shfmt -i 2 -w share/*.sh
	shfmt -i 2 -w *.sh
