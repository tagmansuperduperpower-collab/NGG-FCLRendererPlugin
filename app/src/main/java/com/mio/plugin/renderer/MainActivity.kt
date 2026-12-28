package com.bzlzhh.plugin.ngg

import NGGConfigEditor
import android.Manifest
import android.animation.*
import android.annotation.SuppressLint
import android.app.*
import android.content.*
import android.content.pm.PackageManager
import android.graphics.*
import android.graphics.drawable.*
import android.net.Uri
import android.opengl.EGL14
import android.opengl.GLES20
import android.os.*
import android.provider.Settings
import android.view.*
import android.util.TypedValue
import android.widget.*
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import androidx.core.content.FileProvider
//import com.bzlzhh.plugin.ngg.BuildConfig.useANGLE
import io.noties.markwon.Markwon
import kotlinx.coroutines.*
import okhttp3.*
import java.io.File
import com.google.android.material.button.MaterialButton
import com.google.android.material.divider.MaterialDivider
import com.google.android.material.materialswitch.MaterialSwitch
import com.google.android.material.textview.MaterialTextView
import com.google.android.material.color.MaterialColors
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import android.graphics.drawable.GradientDrawable
import androidx.core.graphics.ColorUtils

class MainActivity : Activity() {
    private val websiteUrl = "https://ng-gl4es.bzlzhh.top"
    private val markdownFileUrl = "https://raw.githubusercontent.com/tagmansuperduperpower-collab/NGG-FCLRendererPlugin/main/NGG/NG-GL4ES/README.md"
    
    private val REQUEST_CODE_PERMISSION = 0x00099
    private val REQUEST_CODE = 12

    // G1GC flags tuned for low-end phones. The launcher controls -Xms/-Xmx and
    // -XX:ActiveProcessorCount (it filters them from user args), so those are
    // intentionally left out.
    private val recommendedJvmArgs =
        "-XX:+UseG1GC -XX:+ParallelRefProcEnabled -XX:MaxGCPauseMillis=100 " +
        "-XX:+UnlockExperimentalVMOptions -XX:+DisableExplicitGC -XX:+AlwaysPreTouch " +
        "-XX:G1NewSizePercent=30 -XX:G1MaxNewSizePercent=40 -XX:G1HeapRegionSize=8M " +
        "-XX:G1ReservePercent=20 -XX:G1HeapWastePercent=5 -XX:G1MixedGCCountTarget=4 " +
        "-XX:InitiatingHeapOccupancyPercent=15 -XX:G1MixedGCLiveThresholdPercent=90 " +
        "-XX:G1RSetUpdatingPauseTimePercent=5 -XX:SurvivorRatio=32 " +
        "-XX:+PerfDisableSharedMem -XX:MaxTenuringThreshold=1 " +
        "-XX:ParallelGCThreads=4 -XX:ConcGCThreads=1"

    // 4 GB phones: fewer GC threads and smaller regions so the GC does not
    // steal CPU from the render thread or fragment the small heap.
    private val recommendedLowRamJvmArgs =
        "-XX:+UseG1GC -XX:+ParallelRefProcEnabled -XX:MaxGCPauseMillis=100 " +
        "-XX:+UnlockExperimentalVMOptions -XX:+DisableExplicitGC -XX:+AlwaysPreTouch " +
        "-XX:G1NewSizePercent=20 -XX:G1MaxNewSizePercent=40 -XX:G1HeapRegionSize=4M " +
        "-XX:G1ReservePercent=15 -XX:G1HeapWastePercent=5 -XX:G1MixedGCCountTarget=4 " +
        "-XX:InitiatingHeapOccupancyPercent=15 -XX:G1MixedGCLiveThresholdPercent=90 " +
        "-XX:G1RSetUpdatingPauseTimePercent=5 -XX:SurvivorRatio=32 " +
        "-XX:+PerfDisableSharedMem -XX:MaxTenuringThreshold=1 " +
        "-XX:ParallelGCThreads=2 -XX:ConcGCThreads=1"

    private var deviceInfoText: TextView? = null
    private var deviceTipText: TextView? = null

    private var ANGLESwitcher: MaterialSwitch? = null
    
    private val client = OkHttpClient()
    private var isMarkdownVisible = false
    private var markdownView: TextView? = null
    private var markdownViewAnimFinished = true
    
    private var hasAllFilesPermission = false
        set(value) {
            if (ANGLESwitcher != null) {
                // ANGLESwitcher!!.isEnabled = value
            }
            field = value
        }
    private var isNoticedAllFilesPermissionMissing = true

    fun Int.dpToPx(): Int =
        TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, this.toFloat(), resources.displayMetrics).toInt()

    @SuppressLint("SetTextI18n")
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        checkPermission()
        if (hasAllFilesPermission) {
            NGGConfigEditor.configRefresh()
        }

        val scrollView = ScrollView(this)
        val layout = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.TOP
            setPadding(32, 32, 32, 32)
        }

        val titleTextView = MaterialTextView(this).apply {
            text = "lightRenDererv1"
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_HeadlineLarge)
            gravity = Gravity.CENTER
            setTypeface(typeface, Typeface.BOLD)
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply {
                topMargin = 32.dpToPx()
                bottomMargin = 16.dpToPx()
            }
        }

        val releaseTextView = MaterialTextView(this).apply {
            text = getAppVersionName()
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_BodyLarge)
            setTextColor(MaterialColors.getColor(this, com.google.android.material.R.attr.colorOnSurfaceVariant, Color.GRAY))
            gravity = Gravity.CENTER
        }

        val byTextView = MaterialTextView(this).apply {
            text = "Original by BZLZHH (NG-GL4ES / Krypton Wrapper)\nFork made by sham"
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_BodyLarge)
            gravity = Gravity.CENTER
        }

        val divider = MaterialDivider(this).apply {
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply {
                topMargin = 100
                bottomMargin = 100
            }
        }

        val horizontalInnerLayout = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER
        }

        val settingText1 = MaterialTextView(this).apply {
            text = "Disable ANGLE"
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_BodyLarge)
            gravity = Gravity.CENTER
        }

        val settingText2 = MaterialTextView(this).apply {
            text = "Enable ANGLE"
            paintFlags = paintFlags or Paint.STRIKE_THRU_TEXT_FLAG
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_BodyLarge)
            gravity = Gravity.CENTER
        }

        ANGLESwitcher = MaterialSwitch(this).apply {
            isChecked = false
            isEnabled = false
            // isEnabled = hasAllFilesPermission
            // setOnCheckedChangeListener { _, _ ->
            //     NGGConfigEditor.configSetInt("enableANGLE", if (isChecked) 1 else 0)
            //     NGGConfigEditor.configSaveToFile()
            //     refreshConfig()
            // }
        }

        horizontalInnerLayout.addView(settingText1.apply { setPadding(0,0,8.dpToPx(),0) })
        horizontalInnerLayout.addView(ANGLESwitcher?.apply { setPadding(8.dpToPx(),0,8.dpToPx(),0) })
        horizontalInnerLayout.addView(settingText2.apply { setPadding(8.dpToPx(),0,0,0) })

        val angleDisabledHint = MaterialTextView(this).apply {
            text = "ANGLE is disabled in this build"
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_BodySmall)
            setTextColor(MaterialColors.getColor(this, com.google.android.material.R.attr.colorOnSurfaceVariant, Color.GRAY))
            gravity = Gravity.CENTER
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply {
                topMargin = 8.dpToPx()
            }
        }

        val divider2 = MaterialDivider(this).apply {
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply {
                topMargin = 100
                bottomMargin = 100
            }
        }

        val goToWebsiteButton = MaterialButton(this).apply {
            text = "Visit Website"
            setOnClickListener {
                val intent = Intent(Intent.ACTION_VIEW, Uri.parse(websiteUrl))
                startActivity(intent)
            }
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                48.dpToPx()
            ).apply { bottomMargin = 16.dpToPx() }

        }

        val shareLogButton = MaterialButton(this).apply {
            text = "Share Log Files"
            setOnClickListener {
                val logFiles = listOf(
                    File(NGGConfigEditor.LOG_FILE_PATH),
                    File(NGGConfigEditor.NGG_LOG_FILE_PATH)
                ).filter { it.exists() }
                if (logFiles.isEmpty()) {
                    Toast.makeText(context, "Log file does not exist!", Toast.LENGTH_SHORT).show()
                } else {
                    try {
                        val uris = ArrayList<Uri>()
                        logFiles.forEach { file ->
                            uris.add(
                                FileProvider.getUriForFile(
                                    context,
                                    "$packageName.fileprovider",
                                    file
                                )
                            )
                        }
                        val shareIntent = if (uris.size == 1) {
                            Intent(Intent.ACTION_SEND).apply {
                                type = "text/plain"
                                putExtra(Intent.EXTRA_STREAM, uris[0])
                                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                            }
                        } else {
                            Intent(Intent.ACTION_SEND_MULTIPLE).apply {
                                type = "text/plain"
                                putParcelableArrayListExtra(Intent.EXTRA_STREAM, uris)
                                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                            }
                        }
                        startActivity(Intent.createChooser(shareIntent, "Share Log Files"))
                    } catch (e: Exception) {
                        e.printStackTrace()
                        Toast.makeText(context, "Failed to share log file!", Toast.LENGTH_SHORT).show()
                    }
                }
            }
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                48.dpToPx()
            ).apply { bottomMargin = 16.dpToPx() }

        }

        val showReadmeButton = MaterialButton(this).apply {
            text = "Show README.md"
            setOnClickListener {
                if (markdownViewAnimFinished) {
                    markdownViewAnimFinished = false
                    isMarkdownVisible = !isMarkdownVisible
                    if (isMarkdownVisible) {
                        text = "Hide README.md"
                        fetchMarkdown(layout)
                    } else {
                        text = "Show README.md"
                        markdownView?.let { hideMarkdownWithAnimation(it, layout) }
                    }
                }
            }
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                48.dpToPx()
            ).apply { bottomMargin = 16.dpToPx() }

        }

        layout.apply {
            addView(titleTextView)
            addView(releaseTextView)
            addView(byTextView)
            addView(divider)
            addView(horizontalInnerLayout)
            addView(angleDisabledHint)
            addView(buildDeviceSection())
            addView(buildPerformanceSection())
            addView(divider2)
            addView(goToWebsiteButton.apply {
                layoutParams = LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT
                ).apply { bottomMargin = 50 }
            })
            addView(shareLogButton.apply {
                layoutParams = LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT
                ).apply { bottomMargin = 50 }
            })
            addView(showReadmeButton)
        }

        scrollView.addView(layout)
        setContentView(scrollView)

        refreshConfig()
        refreshDeviceInfo()
    }

    private fun configIntOr(name: String, def: Int): Int {
        val v = NGGConfigEditor.configGetInt(name)
        return if (v >= 0) v else def
    }

    private fun perfRow(label: String, control: View): LinearLayout {
        return LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply { topMargin = 12.dpToPx() }
            addView(MaterialTextView(this@MainActivity).apply {
                text = label
                setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_BodyMedium)
                layoutParams = LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f)
            })
            control.layoutParams = LinearLayout.LayoutParams(120.dpToPx(), ViewGroup.LayoutParams.WRAP_CONTENT)
            addView(control)
        }
    }

    private fun numberInput(value: Int, description: String): EditText {
        return EditText(this).apply {
            inputType = android.text.InputType.TYPE_CLASS_NUMBER
            isSingleLine = true
            setText(value.toString())
            contentDescription = description
        }
    }

    private fun buildDeviceSection(): LinearLayout {
        val section = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply { topMargin = 40.dpToPx() }
        }
        val title = MaterialTextView(this).apply {
            text = "Device (auto-detected)"
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_TitleMedium)
            gravity = Gravity.CENTER
        }
        deviceInfoText = MaterialTextView(this).apply {
            text = "Detecting GPU, RAM and Vulkan..."
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_BodyMedium)
            gravity = Gravity.CENTER
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply { topMargin = 8.dpToPx() }
        }
        deviceTipText = MaterialTextView(this).apply {
            text = "The plugin picks a low/mid/high profile automatically. " +
                "It never edits your Minecraft options or instance config."
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_BodySmall)
            setTextColor(MaterialColors.getColor(this@MainActivity, com.google.android.material.R.attr.colorOnSurfaceVariant, Color.GRAY))
            gravity = Gravity.CENTER
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply { topMargin = 8.dpToPx() }
        }
        section.addView(title)
        section.addView(deviceInfoText)
        section.addView(deviceTipText)
        return section
    }

    private data class DeviceProfile(
        val gpu: String,
        val gles: String,
        val ramMb: Int,
        val cores: Int,
        val vulkan: String,
        val soc: String,
        val tier: String
    )

    private fun classifyDevice(gpu: String, ramMb: Int, soc: String): String {
        val low = gpu.lowercase()
        val adreno = Regex("adreno[^0-9]*([0-9]{3,4})").find(low)?.groupValues?.get(1)?.toIntOrNull() ?: 0
        val lowSoc = listOf("sm6115", "sm6125", "sm6225", "sdm660", "sdm636", "sdm632", "msm8953", "trinket", "bengal", "khaje")
        val highSoc = listOf("sm8450", "sm8475", "sm8550", "sm8650", "sm8750", "sm7475", "sm7550")
        val socLow = soc.lowercase()
        if (ramMb in 1..4200 || (adreno in 1..610) || lowSoc.any { socLow.contains(it) }) return "low"
        if (adreno >= 700 || ramMb > 8600 || highSoc.any { socLow.contains(it) }) return "high"
        return "mid"
    }

    private fun probeDeviceProfile(): DeviceProfile {
        val (gpu, gles) = getGLInfo()
        val act = getSystemService(ACTIVITY_SERVICE) as ActivityManager
        val mi = ActivityManager.MemoryInfo()
        act.getMemoryInfo(mi)
        val ramMb = (mi.totalMem / (1024L * 1024L)).toInt()
        val cores = Runtime.getRuntime().availableProcessors()
        val pm = packageManager
        val vulkan = when {
            pm.hasSystemFeature("android.hardware.vulkan.version") -> "supported"
            isVulkanSupported(this) -> "supported"
            else -> "not reported"
        }
        val soc = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            (Build.SOC_MODEL ?: Build.HARDWARE ?: "unknown")
        } else {
            Build.HARDWARE ?: "unknown"
        }
        val gpuName = gpu ?: "unknown"
        val tier = classifyDevice(gpuName, ramMb, soc)
        return DeviceProfile(gpuName, gles ?: "unknown", ramMb, cores, vulkan, soc, tier)
    }

    private fun recommendationsForTier(tier: String): String {
        return when (tier) {
            "low" -> "Low-end profile: Minecraft render distance 4-6, simulation distance 4-5, " +
                "particles Minimal, graphics Fast, smooth lighting off, clouds off, entity shadows off, " +
                "mipmap 0-1, GUI scale 1-2. Close background apps while playing.\n" +
                "Mods (Fabric/NeoForge): Sodium or Embeddium + Lithium + FerriteCore + ImmediatelyFast. " +
                "1.8.9 PvP: OptiFine + Patcher, particles Minimal, render distance 4-6."
            "mid" -> "Mid profile (6-8 GB): Minecraft render distance 8-10, simulation distance 6-8, " +
                "particles Decreased, graphics Fast/Fancy, smooth lighting Fast or off, clouds Fast, " +
                "mipmap 1-2, entity distance 75-100%.\n" +
                "Mods (Fabric/NeoForge): Sodium or Embeddium + Lithium + FerriteCore + ImmediatelyFast " +
                "+ EntityCulling. 1.8.9 PvP: OptiFine + Patcher."
            else -> "High profile: Minecraft render distance 12-16, simulation distance 8-12, " +
                "particles Decreased or All, graphics Fancy, smooth lighting on, mipmap 2-4, " +
                "entity distance 100-125%. Shaders only if you accept the FPS cost.\n" +
                "Mods (Fabric/NeoForge): Sodium or Embeddium + Lithium + FerriteCore + ImmediatelyFast " +
                "+ EntityCulling. 1.8.9 PvP: OptiFine + Patcher."
        }
    }

    private fun refreshDeviceInfo() {
        val infoView = deviceInfoText ?: return
        val tipView = deviceTipText ?: return
        GlobalScope.launch {
            val profile = withContext(Dispatchers.IO) {
                try { probeDeviceProfile() } catch (e: Exception) {
                    DeviceProfile("unknown", "unknown", 0, 1, "unknown", "unknown", "mid")
                }
            }
            withContext(Dispatchers.Main) {
                infoView.text = "GPU: ${profile.gpu}\n" +
                    "RAM: ${"%.1f".format(profile.ramMb / 1024.0)} GB | CPU: ${profile.cores} cores | " +
                    "GLES: ${profile.gles} | Vulkan: ${profile.vulkan}\n" +
                    "SoC: ${profile.soc} | Tier: ${profile.tier.uppercase()}\n" +
                    "ADPF target is auto (low 14 / mid 12 / high 10 ms) unless you set it below."
                tipView.text = recommendationsForTier(profile.tier) +
                    "\nThis app never edits Minecraft options or instance config."
            }
        }
    }

    private fun buildPerformanceSection(): LinearLayout {
        val section = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply {
                topMargin = 60.dpToPx()
                bottomMargin = 20.dpToPx()
            }
        }

        val upscaleInitialOn = configIntOr("upscale", 0) != 0
        val scaleInput = numberInput(
            if (upscaleInitialOn) configIntOr("upscale_scale", 70) else 100,
            "Upscale scale percent"
        )
        val sharpInput = numberInput(configIntOr("upscale_sharpness", 25), "Sharpness percent")
        val targetInput = numberInput(configIntOr("adpf_target_ms", 0), "ADPF target milliseconds (0 = auto)")
        val upscaleSwitch = MaterialSwitch(this).apply {
            isChecked = upscaleInitialOn
            contentDescription = "Optional resolution upscaler"
        }
        val adpfSwitch = MaterialSwitch(this).apply {
            isChecked = configIntOr("adpf", 1) != 0
            contentDescription = "ADPF frame hints"
        }
        val bigcoreSwitch = MaterialSwitch(this).apply {
            isChecked = configIntOr("bigcore", 1) != 0
            contentDescription = "Big-core render thread affinity"
        }

        val title = MaterialTextView(this).apply {
            text = "Performance (restart game to apply)"
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_TitleMedium)
            gravity = Gravity.CENTER
        }
        val hint = MaterialTextView(this).apply {
            text = "Native Minecraft visuals are the default (100% resolution, no blur). " +
                "The optional spatial upscaler is off; turn it on only if you need more FPS and accept softer text. " +
                "Hardware auto-detect tunes shader/program cache budgets and ADPF target per device tier; " +
                "ADPF frame hints and big-core affinity stay on."
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_BodySmall)
            setTextColor(MaterialColors.getColor(this@MainActivity, com.google.android.material.R.attr.colorOnSurfaceVariant, Color.GRAY))
            gravity = Gravity.CENTER
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply { topMargin = 8.dpToPx() }
        }

        val saveButton = MaterialButton(this).apply {
            text = "Save Performance Settings"
            setOnClickListener {
                if (!hasAllFilesPermission) {
                    Toast.makeText(this@MainActivity, "Storage permission is required to save settings", Toast.LENGTH_LONG).show()
                    return@setOnClickListener
                }
                val rawScale = (scaleInput.text.toString().toIntOrNull() ?: 100).coerceIn(0, 100)
                val upscaleOn = upscaleSwitch.isChecked
                val scale = if (upscaleOn) {
                    (if (rawScale in 30..99) rawScale else 70).coerceIn(30, 99)
                } else {
                    100
                }
                val sharp = (sharpInput.text.toString().toIntOrNull() ?: 25).coerceIn(0, 200)
                val target = (targetInput.text.toString().toIntOrNull() ?: 0).coerceIn(0, 33)
                NGGConfigEditor.configSetInt("upscale", if (upscaleOn) 1 else 0)
                NGGConfigEditor.configSetInt("upscale_scale", scale)
                NGGConfigEditor.configSetInt("upscale_sharpness", sharp)
                NGGConfigEditor.configSetInt("adpf_target_ms", if (target == 0 || target >= 4) target else 4)
                NGGConfigEditor.configSetInt("adpf", if (adpfSwitch.isChecked) 1 else 0)
                NGGConfigEditor.configSetInt("bigcore", if (bigcoreSwitch.isChecked) 1 else 0)
                NGGConfigEditor.configSaveToFile()
                Toast.makeText(this@MainActivity, "Saved. Restart the game to apply.", Toast.LENGTH_LONG).show()
            }
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply { topMargin = 24.dpToPx() }
        }

        val jvmButton = MaterialButton(this).apply {
            text = "Copy Recommended JVM Args (6-8 GB)"
            setOnClickListener {
                val clipboard = getSystemService(CLIPBOARD_SERVICE) as ClipboardManager
                clipboard.setPrimaryClip(ClipData.newPlainText("lightRenDererv1 JVM args", recommendedJvmArgs))
                Toast.makeText(
                    this@MainActivity,
                    "Copied. Paste in launcher Java args (leave RAM setting alone).",
                    Toast.LENGTH_LONG
                ).show()
            }
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply { topMargin = 16.dpToPx() }
        }

        val lowRamJvmButton = MaterialButton(this).apply {
            text = "Copy Low-RAM JVM Args (4 GB)"
            setOnClickListener {
                val clipboard = getSystemService(CLIPBOARD_SERVICE) as ClipboardManager
                clipboard.setPrimaryClip(ClipData.newPlainText("lightRenDererv1 low-RAM JVM args", recommendedLowRamJvmArgs))
                Toast.makeText(
                    this@MainActivity,
                    "Copied low-RAM G1GC args. Leave the launcher RAM setting alone.",
                    Toast.LENGTH_LONG
                ).show()
            }
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply { topMargin = 12.dpToPx() }
        }

        val jvmHint = MaterialTextView(this).apply {
            text = "JVM tips: G1GC low-pause flags tuned for phones. The launcher sets " +
                "-Xms/-Xmx and -XX:ActiveProcessorCount itself; paste these in the launcher's Java arguments " +
                "or the instance's jvmArgs. Use the 4 GB set with ParallelGCThreads=2 and 4M regions on 4 GB phones."
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_BodySmall)
            setTextColor(MaterialColors.getColor(this@MainActivity, com.google.android.material.R.attr.colorOnSurfaceVariant, Color.GRAY))
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply { topMargin = 8.dpToPx() }
        }

        section.addView(title)
        section.addView(hint)
        section.addView(perfRow("Optional upscaler (off = native visuals)", upscaleSwitch))
        section.addView(perfRow("Upscale scale % (30-99 when enabled)", scaleInput))
        section.addView(perfRow("Sharpness % (only when upscaler on)", sharpInput))
        section.addView(perfRow("ADPF target ms (0=auto, 4-33)", targetInput))
        section.addView(perfRow("ADPF frame hints", adpfSwitch))
        section.addView(perfRow("Big-core render thread", bigcoreSwitch))
        section.addView(saveButton)
        section.addView(jvmButton)
        section.addView(lowRamJvmButton)
        section.addView(jvmHint)
        return section
    }

    private fun checkPermission() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            if (Environment.isExternalStorageManager()) {
                hasAllFilesPermission = true
            } else {
                MaterialAlertDialogBuilder(this)
                    .setTitle("Permission Request")
                    .setMessage("lightRenDererv1 needs All Files Access permission to read and save its settings. Grant permission?")
                    .setPositiveButton("Yes") { _: DialogInterface?, _: Int ->
                        val intent = Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION)
                        intent.data = Uri.parse("package:" + this.packageName)
                        startActivityForResult(intent, REQUEST_CODE)
                        isNoticedAllFilesPermissionMissing = false
                    }
                    .setNegativeButton("No") { _: DialogInterface?, _: Int ->
                        isNoticedAllFilesPermissionMissing = true
                        Toast.makeText(
                            this,
                            "Settings will not work without this permission",
                            Toast.LENGTH_SHORT
                        ).show()
                    }
                    .setOnKeyListener { _, keyCode, _ ->
                        keyCode == KeyEvent.KEYCODE_BACK
                    }
                    .setCancelable(false)
                    .show()
            }
        } else {
            if (ContextCompat.checkSelfPermission(
                    this,
                    Manifest.permission.WRITE_EXTERNAL_STORAGE
                ) != PackageManager.PERMISSION_GRANTED
            ) {
                ActivityCompat.requestPermissions(
                    this,
                    arrayOf(Manifest.permission.WRITE_EXTERNAL_STORAGE),
                    REQUEST_CODE_PERMISSION
                )
            }
            if (ContextCompat.checkSelfPermission(
                    this,
                    Manifest.permission.WRITE_EXTERNAL_STORAGE
                ) != PackageManager.PERMISSION_GRANTED
            ) {
                hasAllFilesPermission = true
            } else {
                Toast.makeText(this, "Settings will not work without this permission", Toast.LENGTH_SHORT)
                    .show()
                hasAllFilesPermission = false
            }
        }

    }

    private fun isVulkanSupported(context: Context): Boolean {
        val packageManager = context.packageManager
        val hasVulkanLevel1 = packageManager.hasSystemFeature("android.hardware.vulkan.level")
        val hasVulkanBasic = packageManager.hasSystemFeature("android.hardware.vulkan.version")
        return hasVulkanLevel1 || hasVulkanBasic
    }
    
    private fun checkVulkanSupportability(context: Context) {
        if (!isVulkanSupported(context)) {
            AlertDialog.Builder(context)
                .setTitle("Warning")
                .setMessage("This device does not support Vulkan, so the ANGLE version of lightRenDererv1 cannot be used.\n\nPlease download the NO-ANGLE build from the website.")
                .setPositiveButton("Visit Website") { _: DialogInterface?, _: Int ->
                    val intent = Intent(Intent.ACTION_VIEW, Uri.parse(websiteUrl))
                    startActivity(intent)
                }
                .setNegativeButton("Continue Anyway") { _: DialogInterface?, _: Int ->  }
                .setOnKeyListener { _, keyCode, _ ->
                    keyCode == KeyEvent.KEYCODE_BACK
                }
                .setCancelable(false)
                .show()
        }
    }
    
    private fun getGLInfo(): Pair<String?, String?> {
        val eglDisplay = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
        if (eglDisplay == EGL14.EGL_NO_DISPLAY) {
            return Pair(null, null)
        }
        val version = IntArray(2)
        if (!EGL14.eglInitialize(eglDisplay, version, 0, version, 1)) {
            return Pair(null, null)
        }
        val configAttributes = intArrayOf(
            EGL14.EGL_RED_SIZE, 8,
            EGL14.EGL_GREEN_SIZE, 8,
            EGL14.EGL_BLUE_SIZE, 8,
            EGL14.EGL_RENDERABLE_TYPE, EGL14.EGL_OPENGL_ES2_BIT,
            EGL14.EGL_NONE
        )
        val eglConfigs = arrayOfNulls<android.opengl.EGLConfig>(1)
        val numConfigs = IntArray(1)
        if (!EGL14.eglChooseConfig(eglDisplay, configAttributes, 0, eglConfigs, 0, eglConfigs.size, numConfigs, 0)) {
            EGL14.eglTerminate(eglDisplay)
            return Pair(null, null)
        }
        val contextAttributes = intArrayOf(
            EGL14.EGL_CONTEXT_CLIENT_VERSION, 2,
            EGL14.EGL_NONE
        )
        val eglContext = EGL14.eglCreateContext(eglDisplay, eglConfigs[0], EGL14.EGL_NO_CONTEXT, contextAttributes, 0)
        if (eglContext == EGL14.EGL_NO_CONTEXT) {
            EGL14.eglTerminate(eglDisplay)
            return Pair(null, null)
        }
        val surfaceAttributes = intArrayOf(EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE)
        val eglSurface = EGL14.eglCreatePbufferSurface(eglDisplay, eglConfigs[0], surfaceAttributes, 0)
        if (eglSurface == EGL14.EGL_NO_SURFACE) {
            EGL14.eglDestroyContext(eglDisplay, eglContext)
            EGL14.eglTerminate(eglDisplay)
            return Pair(null, null)
        }
        if (!EGL14.eglMakeCurrent(eglDisplay, eglSurface, eglSurface, eglContext)) {
            EGL14.eglDestroySurface(eglDisplay, eglSurface)
            EGL14.eglDestroyContext(eglDisplay, eglContext)
            EGL14.eglTerminate(eglDisplay)
            return Pair(null, null)
        }
        val renderer = GLES20.glGetString(GLES20.GL_RENDERER)
        val glVersion = GLES20.glGetString(GLES20.GL_VERSION)
        val gles = Regex("OpenGL ES ([0-9]+\\.[0-9]+)").find(glVersion ?: "")
            ?.groupValues?.get(1) ?: glVersion
        EGL14.eglMakeCurrent(eglDisplay, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT)
        EGL14.eglDestroySurface(eglDisplay, eglSurface)
        EGL14.eglDestroyContext(eglDisplay, eglContext)
        EGL14.eglTerminate(eglDisplay)
        return Pair(renderer, gles)
    }

    private fun getGPUName(): String? {
        return getGLInfo().first
    }

    private fun getGPUNameLegacy(): String? {
        val eglDisplay = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
        if (eglDisplay == EGL14.EGL_NO_DISPLAY) {
            return null
        }

        val version = IntArray(2)
        if (!EGL14.eglInitialize(eglDisplay, version, 0, version, 1)) {
            return null
        }

        val configAttributes = intArrayOf(
            EGL14.EGL_RED_SIZE, 8,
            EGL14.EGL_GREEN_SIZE, 8,
            EGL14.EGL_BLUE_SIZE, 8,
            EGL14.EGL_RENDERABLE_TYPE, EGL14.EGL_OPENGL_ES2_BIT,
            EGL14.EGL_NONE
        )
        val eglConfigs = arrayOfNulls<android.opengl.EGLConfig>(1)
        val numConfigs = IntArray(1)
        if (!EGL14.eglChooseConfig(eglDisplay, configAttributes, 0, eglConfigs, 0, eglConfigs.size, numConfigs, 0)) {
            EGL14.eglTerminate(eglDisplay)
            return null
        }
        val contextAttributes = intArrayOf(
            EGL14.EGL_CONTEXT_CLIENT_VERSION, 2,
            EGL14.EGL_NONE
        )
        val eglContext = EGL14.eglCreateContext(eglDisplay, eglConfigs[0], EGL14.EGL_NO_CONTEXT, contextAttributes, 0)
        if (eglContext == EGL14.EGL_NO_CONTEXT) {
            EGL14.eglTerminate(eglDisplay)
            return null
        }
        val surfaceAttributes = intArrayOf(EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE)
        val eglSurface = EGL14.eglCreatePbufferSurface(eglDisplay, eglConfigs[0], surfaceAttributes, 0)
        if (eglSurface == EGL14.EGL_NO_SURFACE) {
            EGL14.eglDestroyContext(eglDisplay, eglContext)
            EGL14.eglTerminate(eglDisplay)
            return null
        }
        if (!EGL14.eglMakeCurrent(eglDisplay, eglSurface, eglSurface, eglContext)) {
            EGL14.eglDestroySurface(eglDisplay, eglSurface)
            EGL14.eglDestroyContext(eglDisplay, eglContext)
            EGL14.eglTerminate(eglDisplay)
            return null
        }
        val renderer = GLES20.glGetString(GLES20.GL_RENDERER)
        EGL14.eglMakeCurrent(eglDisplay, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT)
        EGL14.eglDestroySurface(eglDisplay, eglSurface)
        EGL14.eglDestroyContext(eglDisplay, eglContext)
        EGL14.eglTerminate(eglDisplay)
        return renderer
    }
    
    private fun checkAdreno740() {
        //val renderer = getGPUName()
        //if (renderer != null && renderer.contains("Adreno", ignoreCase = true) && renderer.contains("740", ignoreCase = true)) {
        //    // device is Adreno 740
        //    if (useANGLE)
        //        AlertDialog.Builder(this)
        //            .setTitle("Warning")
        //            .setMessage("Adreno 740 detected! The ANGLE build may show severe rendering errors on Adreno 740. Download the NO-ANGLE build instead.")
        //            .setPositiveButton("Visit Website") { _: DialogInterface?, _: Int ->
        //                val intent = Intent(Intent.ACTION_VIEW, Uri.parse(websiteUrl))
        //                startActivity(intent)
        //            }
        //            .setNegativeButton("Continue Anyway") { _: DialogInterface?, _: Int ->  }
        //            .setOnKeyListener { _, keyCode, _ ->
        //                keyCode == KeyEvent.KEYCODE_BACK
        //            }
        //            .setCancelable(false)
        //            .show()
        //} else {
        //    if (!useANGLE)
        //     AlertDialog.Builder(this)
        //         .setTitle("Warning")
        //         .setMessage("Non-Adreno 740 GPU detected! The non-ANGLE build may have shader issues and lower performance. Download the build without NO-ANGLE in its name.")
        //         .setPositiveButton("Visit Website") { _: DialogInterface?, _: Int ->
        //             val intent = Intent(Intent.ACTION_VIEW, Uri.parse(websiteUrl))
        //             startActivity(intent)
        //         }
        //         .setNegativeButton("Continue Anyway") { _: DialogInterface?, _: Int ->  }
        //         .setOnKeyListener { _, keyCode, _ ->
        //             keyCode == KeyEvent.KEYCODE_BACK
        //         }
        //         .setCancelable(false)
        //         .show()
        //}
    }

    @OptIn(DelicateCoroutinesApi::class)
    private fun fetchMarkdown(layout: LinearLayout) {
        GlobalScope.launch {
            val markdownContent = getMarkdownFromGitHub()
            withContext(Dispatchers.Main) {
                renderMarkdownWithAnimation(markdownContent, layout)
            }
        }
    }

    private fun getMarkdownFromGitHub(): String? {
        val request = Request.Builder().url(markdownFileUrl).build()
        return try {
            val response: Response = client.newCall(request).execute()
            if (response.isSuccessful) {
                response.body?.string()
            } else {
                "Failed to get text from $markdownFileUrl"
            }
        } catch (e: Exception) {
            e.printStackTrace()
            "Failed to get text from $markdownFileUrl"
        }
    }

    private fun renderMarkdownWithAnimation(markdownContent: String?, layout: LinearLayout) {
        if (markdownContent.isNullOrEmpty()) return

        val markwon = Markwon.create(this)

        val baseColor = MaterialColors.getColor(this, com.google.android.material.R.attr.colorPrimary, Color.BLUE)
        val backgroundColor = ColorUtils.setAlphaComponent(baseColor, (0.0618f * 255).toInt())

        markdownView = TextView(this).apply {
            textSize = 16f
            setTextColor(MaterialColors.getColor(this, com.google.android.material.R.attr.colorOnSurfaceVariant, Color.BLACK))
            gravity = Gravity.START
            alpha = 0f
            translationY = resources.displayMetrics.heightPixels.toFloat() * 0.3f

            setPadding(60, 40, 60, 40)

            val shape = GradientDrawable()
            shape.shape = GradientDrawable.RECTANGLE
            shape.cornerRadius = 100f
            shape.setColor(backgroundColor) // subtle tint of the theme color
            background = shape
        }
        markwon.setMarkdown(markdownView!!, markdownContent)
        layout.addView(markdownView)
        markdownView!!.layoutParams =
            (markdownView!!.layoutParams as ViewGroup.MarginLayoutParams).apply {
                topMargin = 40
            }

        val alphaAnimator = ObjectAnimator.ofFloat(markdownView, View.ALPHA, 0f, 1f)
        val translationYAnimator = ObjectAnimator.ofFloat(
            markdownView,
            View.TRANSLATION_Y,
            resources.displayMetrics.heightPixels.toFloat() * 0.3f,
            0f
        )

        AnimatorSet().apply {
            playTogether(alphaAnimator, translationYAnimator)
            duration = 300
            interpolator = android.view.animation.DecelerateInterpolator()
            addListener(object : Animator.AnimatorListener {
                override fun onAnimationStart(p0: Animator) {}
                override fun onAnimationEnd(animation: Animator) {
                    markdownViewAnimFinished = true
                }

                override fun onAnimationCancel(p0: Animator) {}
                override fun onAnimationRepeat(p0: Animator) {}
            })
            start()
        }
    }

    private fun hideMarkdownWithAnimation(view: View, layout: LinearLayout) {
        val alphaAnimator = ObjectAnimator.ofFloat(view, View.ALPHA, 1f, 0f)
        val translationYAnimator = ObjectAnimator.ofFloat(
            view,
            View.TRANSLATION_Y,
            0f,
            resources.displayMetrics.heightPixels.toFloat() * 0.3f
        )

        AnimatorSet().apply {
            playTogether(alphaAnimator, translationYAnimator)
            duration = 300
            interpolator = android.view.animation.AccelerateDecelerateInterpolator()
            addListener(object : Animator.AnimatorListener {
                override fun onAnimationStart(animation: Animator) {}
                override fun onAnimationEnd(animation: Animator) {
                    layout.removeView(view)
                    markdownView = null
                    markdownViewAnimFinished = true
                }

                override fun onAnimationCancel(animation: Animator) {}
                override fun onAnimationRepeat(animation: Animator) {}
            })
            start()
        }
    }

    private fun getAppVersionName(): String {
        return try {
            val packageInfo =
                packageManager.getPackageInfo(packageName, PackageManager.GET_META_DATA)
            packageInfo.versionName ?: "Unknown Version"
        } catch (e: PackageManager.NameNotFoundException) {
            e.printStackTrace()
            "Unknown Version"
        }
    }

    override fun onResume() {
        super.onResume()
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            if (Environment.isExternalStorageManager()) {
                hasAllFilesPermission = true
                isNoticedAllFilesPermissionMissing = false
            } else {
                if (!isNoticedAllFilesPermissionMissing)
                    Toast.makeText(this, "Settings will not work without this permission", Toast.LENGTH_SHORT).show()
                isNoticedAllFilesPermissionMissing = true
                hasAllFilesPermission = false
            }
        }
        refreshConfig()
    }
    
    private fun refreshConfig() {
        if(hasAllFilesPermission) {
            NGGConfigEditor.configRefresh()
            var changed = false
            // val ANGLE = NGGConfigEditor.configGetInt("enableANGLE")
            // ANGLESwitcher?.isChecked = ANGLE == 1

            // if (ANGLE != 0 && ANGLE != 1) {
            //     changed = true
            //     NGGConfigEditor.configSetInt("enableANGLE", 1)
            // }
            // if (changed) {
            //     NGGConfigEditor.configSaveToFile()
            // }
        }
    }
}
