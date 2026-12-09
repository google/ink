"""Rule for combining Ink headers for native cinterop into a single file for export."""

def _ink_combine_headers_impl(ctx):
    ordered_headers = []
    seen = {}
    for target in ctx.attr.base_srcs:
        for header in sorted(target.files.to_list(), key = lambda h: h.path):
            if header.path not in seen:
                seen[header.path] = True
                ordered_headers.append(header)
    for header in sorted(ctx.files.srcs, key = lambda h: h.path):
        if header.path not in seen:
            seen[header.path] = True
            ordered_headers.append(header)

    args = ctx.actions.args()
    args.add_all(ordered_headers)
    ctx.actions.run_shell(
        outputs = [ctx.outputs.out],
        inputs = ordered_headers,
        mnemonic = "InkCombineHeaders",
        arguments = [args],
        command = "sed -E '/^#include \"(third_party\\/)?ink\\//d' \"$@\" > {}".format(
            ctx.outputs.out.path,
        ),
    )

ink_combine_headers = rule(
    attrs = {
        "base_srcs": attr.label_list(),
        "srcs": attr.label_list(),
        "out": attr.output(mandatory = True),
    },
    implementation = _ink_combine_headers_impl,
)
