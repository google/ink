# Copyright 2026 Google LLC
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""Rule for combining Ink headers for native cinterop into a single file for export."""

def _ink_combine_headers_impl(ctx):
    headers = ctx.files.srcs
    args = ctx.actions.args()
    args.add(ctx.outputs.out)
    args.add_all(headers)
    ctx.actions.run(
        outputs = [ctx.outputs.out],
        inputs = headers,
        executable = ctx.executable._combine_headers,
        arguments = [args],
        mnemonic = "InkCombineHeaders",
    )

ink_combine_headers = rule(
    attrs = {
        "srcs": attr.label_list(allow_files = [".h"]),
        "out": attr.output(mandatory = True),
        "_combine_headers": attr.label(
            default = Label("//ink/kmp:combine_headers"),
            executable = True,
            cfg = "exec",
        ),
    },
    implementation = _ink_combine_headers_impl,
)
