package com.mbucchia.cxrclient

import android.app.Activity
import android.os.Bundle
import android.widget.TextView

// Placeholder screen, until the app serves and opens the CloudXR.js client.
class MainActivity : Activity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(TextView(this).apply { text = getString(R.string.app_name) })
    }
}
