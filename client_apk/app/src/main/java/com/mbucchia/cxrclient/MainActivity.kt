package com.mbucchia.cxrclient

import android.app.Activity
import android.content.ActivityNotFoundException
import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.util.Log
import android.view.Gravity
import android.widget.Button
import android.widget.LinearLayout
import android.widget.TextView
import java.io.IOException

// Starts the web server and opens the web client in the browser.
class MainActivity : Activity() {
    companion object {
        private const val TAG = "MainActivity"
        // The Meta Quest Browser, which supports WebXR.
        private const val QUEST_BROWSER_PACKAGE = "com.oculus.browser"
    }

    private lateinit var status: TextView

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        status = TextView(this).apply { textSize = 18f }
        val openButton = Button(this).apply {
            text = getString(R.string.open_browser)
            setOnClickListener { if (startServer()) openBrowser() }
        }
        val stopButton = Button(this).apply {
            text = getString(R.string.stop)
            setOnClickListener {
                stopService(Intent(this@MainActivity, WebServerService::class.java))
                finish()
            }
        }
        setContentView(
            LinearLayout(this).apply {
                orientation = LinearLayout.VERTICAL
                gravity = Gravity.CENTER
                setPadding(48, 48, 48, 48)
                addView(status)
                addView(openButton)
                addView(stopButton)
            }
        )

        // Open the browser right away, but not again when the activity is only recreated (eg: after a configuration
        // change).
        if (startServer() && savedInstanceState == null) {
            openBrowser()
        }
    }

    private fun startServer(): Boolean {
        try {
            WebServer.start(applicationContext.assets)
        } catch (e: IOException) {
            Log.e(TAG, "Failed to start the web server", e)
            status.text = getString(R.string.status_failed, e.message)
            return false
        }
        startForegroundService(Intent(this, WebServerService::class.java))
        status.text = getString(R.string.status_running, WebServer.URL)
        return true
    }

    private fun openBrowser() {
        val intent = Intent(Intent.ACTION_VIEW, Uri.parse(WebServer.URL)).setPackage(QUEST_BROWSER_PACKAGE)
        try {
            startActivity(intent)
        } catch (e: ActivityNotFoundException) {
            // Not on a Quest: use the default browser.
            startActivity(intent.setPackage(null))
        }
    }
}
