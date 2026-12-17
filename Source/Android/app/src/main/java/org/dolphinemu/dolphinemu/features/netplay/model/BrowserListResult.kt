// SPDX-License-Identifier: GPL-2.0-or-later

package org.dolphinemu.dolphinemu.features.netplay.model

import androidx.annotation.Keep

@Keep
data class BrowserListResult(
    val sessions: Array<NetplayBrowserSession>,
    val error: String,
)
