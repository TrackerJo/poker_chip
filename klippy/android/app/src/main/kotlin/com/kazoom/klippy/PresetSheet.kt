package com.kazoom.klippy

import android.content.Context
import android.icu.text.BreakIterator
import android.text.InputType
import android.view.Gravity
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowManager
import android.view.accessibility.AccessibilityEvent
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.core.view.ViewCompat
import androidx.core.widget.doAfterTextChanged
import com.google.android.material.R as MaterialR
import com.google.android.material.bottomsheet.BottomSheetBehavior
import com.google.android.material.bottomsheet.BottomSheetDialog
import com.google.android.material.bottomsheet.BottomSheetDragHandleView
import com.google.android.material.button.MaterialButton
import com.google.android.material.textfield.TextInputEditText
import com.google.android.material.textfield.TextInputLayout
import io.flutter.plugin.common.MethodChannel
import kotlin.math.roundToInt

private const val nameLimit = 48

internal class PresetSheet(
    context: Context,
    private val channel: MethodChannel,
    dark: Boolean,
    title: String,
    initialName: String,
    initialUrl: String,
) : BottomSheetDialog(
    context,
    if (dark) MaterialR.style.Theme_Material3_Dark_BottomSheetDialog
    else MaterialR.style.Theme_Material3_Light_BottomSheetDialog,
) {
    private val content = LinearLayout(this.context).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(24), 0, dp(24), dp(24))
        isFocusableInTouchMode = true
    }
    private val nameField = TextInputLayout(this.context, null, MaterialR.attr.textInputOutlinedStyle).apply {
        hint = "Name"
        counterMaxLength = nameLimit
        setLengthCounter { text ->
            val boundaries = BreakIterator.getCharacterInstance()
            boundaries.setText(text?.toString().orEmpty())
            var count = 0
            while (boundaries.next() != BreakIterator.DONE) count++
            count
        }
        isCounterEnabled = true
    }
    private val name = TextInputEditText(nameField.context).apply {
        inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_CAP_SENTENCES
        isSingleLine = true
        setText(initialName)
    }
    private val urlField = TextInputLayout(this.context, null, MaterialR.attr.textInputOutlinedStyle).apply {
        hint = "Link"
    }
    private val url = TextInputEditText(urlField.context).apply {
        inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI
        isSingleLine = true
        setText(initialUrl)
    }
    private val cancel = MaterialButton(this.context, null, MaterialR.attr.borderlessButtonStyle).apply {
        text = "Cancel"
        setOnClickListener { dismiss() }
    }
    private val save = MaterialButton(this.context).apply {
        text = "Save preset"
        isEnabled = false
        setOnClickListener { savePreset() }
    }
    private var revision = 0

    init {
        val heading = TextView(this.context).apply {
            text = title
            setTextAppearance(MaterialR.style.TextAppearance_Material3_TitleLarge)
            ViewCompat.setAccessibilityHeading(this, true)
        }
        content.addView(LinearLayout(this.context).apply {
            gravity = Gravity.CENTER_VERTICAL
            addView(heading, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
            addView(cancel)
        })
        nameField.addView(name, MATCH_PARENT, WRAP_CONTENT)
        urlField.addView(url, MATCH_PARENT, WRAP_CONTENT)
        content.addView(nameField, fieldLayout())
        content.addView(urlField, fieldLayout())
        content.addView(save, fieldLayout())

        setContentView(LinearLayout(this.context).apply {
            orientation = LinearLayout.VERTICAL
            addView(BottomSheetDragHandleView(context), MATCH_PARENT, WRAP_CONTENT)
            addView(ScrollView(context).apply { addView(content) }, MATCH_PARENT, WRAP_CONTENT)
        })
        window?.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE or
            WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN)
        behavior.state = BottomSheetBehavior.STATE_EXPANDED
        content.requestFocus()
        name.doAfterTextChanged { validate() }
        url.doAfterTextChanged { validate() }
        setOnShowListener { validate() }
        setDismissWithAnimation(true)
    }

    private fun dp(value: Int) = (value * context.resources.displayMetrics.density).roundToInt()

    private fun fieldLayout() = LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply {
        topMargin = dp(8)
    }

    private fun arguments() = mapOf("name" to name.text.toString(), "url" to url.text.toString())

    private fun validate() {
        val request = ++revision
        save.isEnabled = false
        urlField.error = null
        channel.invokeMethod("validate", arguments(), object : MethodChannel.Result {
            override fun success(result: Any?) {
                if (!isShowing || request != revision) return
                val draft = result as? Map<*, *> ?: return
                urlField.helperText = draft["detail"] as? String
                save.isEnabled = draft["ready"] == true
            }

            override fun error(code: String, message: String?, details: Any?) = Unit
            override fun notImplemented() = Unit
        })
    }

    private fun savePreset() {
        setSaving(true)
        channel.invokeMethod("save", arguments(), object : MethodChannel.Result {
            override fun success(result: Any?) {
                if (!isShowing) return
                if (result == null) dismiss() else showError(result.toString())
            }

            override fun error(code: String, message: String?, details: Any?) = showError(message)
            override fun notImplemented() = showError(null)
        })
    }

    private fun showError(message: String?) {
        if (!isShowing) return
        setSaving(false)
        urlField.error = message ?: "Couldn’t save preset."
        urlField.sendAccessibilityEvent(AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED)
    }

    private fun setSaving(saving: Boolean) {
        setCancelable(!saving)
        behavior.isDraggable = !saving
        name.isEnabled = !saving
        url.isEnabled = !saving
        cancel.isEnabled = !saving
        save.isEnabled = !saving
    }
}
