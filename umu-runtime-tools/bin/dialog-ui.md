---
title: umu-runtime-dialog-ui
section: 1
...

<!-- This document:
Copyright 2024 Collabora Ltd.
SPDX-License-Identifier: MIT
-->

# NAME

umu-runtime-dialog-ui - user interface implementation for **umu-runtime-dialog**(1)

# SYNOPSIS

**umu-runtime-dialog-ui**
**--check-features=**_FEATURES_

**umu-runtime-dialog-ui**
**--error**|**--warning**|**--info**
[*OPTIONS*...]

**umu-runtime-dialog-ui**
**--progress**
[*OPTIONS*...]

# DESCRIPTION

**umu-runtime-dialog-ui** is a sample implementation of a user interface
dialog for **umu-runtime-dialog**(1).

It is intended to be invoked via **umu-runtime-dialog**(1) and not directly.

# MODES

Exactly one mode argument must be provided.
See **umu-runtime-dialog**(1) for a list of the possible modes.

# OPTIONS

See **umu-runtime-dialog**(1) for a list of the possible options.

# ENVIRONMENT

`UMU_RUNTIME_DIALOG_FULLSCREEN`
:   If set to a non-empty value other than `0`, the user interface will be
    displayed full-screen.

`XDG_CURRENT_DESKTOP`
:   If set to `gamescope`, the user interface will be displayed full-screen.

# EXIT STATUS

0
:   The user interface was presented successfully.

Any other value
:   The user interface was not presented successfully, or was presented
    successfully but cancelled by the user.

<!-- vim:set sw=4 sts=4 et: -->

