// SPDX-License-Identifier: GPL-2.0-or-later

package org.dolphinemu.dolphinemu.features.netplay.model

import androidx.annotation.Keep

@Keep
data class NetplayBrowserSession(
    val name: String,
    val gameId: String,
    val playerCount: Int,
    val inGame: Boolean,
    val hasPassword: Boolean,
    val method: String,
    val serverId: String,
    val port: Int,
)
