"""Bazel rule that packages daijin as a Termux .deb."""

def _daijin_deb_impl(ctx):
    out = ctx.outputs.out
    args = ctx.actions.args()
    args.add(out.path)
    args.add(ctx.file.binary.path)
    args.add(ctx.attr.architecture)
    args.add(ctx.attr.package)
    args.add(ctx.attr.version)
    args.add(ctx.attr.maintainer)
    args.add(ctx.attr.description)
    args.add(ctx.attr.homepage)
    args.add(ctx.attr.depends)

    ctx.actions.run(
        executable = ctx.file._mkdeb,
        arguments = [args],
        inputs = [ctx.file.binary],
        outputs = [out],
        mnemonic = "MakeDeb",
        progress_message = "Building Termux package %s" % out.short_path,
        use_default_shell_env = True,
    )
    return [DefaultInfo(files = depset([out]))]

daijin_deb = rule(
    implementation = _daijin_deb_impl,
    attrs = {
        "out": attr.output(mandatory = True),
        "binary": attr.label(
            mandatory = True,
            allow_single_file = True,
        ),
        "architecture": attr.string(mandatory = True),
        "package": attr.string(default = "daijin"),
        "version": attr.string(mandatory = True),
        "maintainer": attr.string(mandatory = True),
        "description": attr.string(mandatory = True),
        "homepage": attr.string(default = ""),
        "depends": attr.string(default = ""),
        "_mkdeb": attr.label(
            default = Label("//tools:mkdeb.sh"),
            allow_single_file = True,
        ),
    },
)
