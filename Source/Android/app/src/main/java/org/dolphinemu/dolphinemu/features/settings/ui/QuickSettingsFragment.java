
package org.dolphinemu.dolphinemu.features.settings.ui;

import java.util.ArrayList;

import android.content.Context;
import android.content.SharedPreferences;
import android.content.res.Resources;
import android.os.Bundle;
import android.view.View;
import android.view.ViewGroup;
import android.view.LayoutInflater;
import android.widget.Toast;
import android.widget.Button;
import android.widget.SeekBar;
import android.widget.TextView;
import android.widget.LinearLayout;
import android.widget.RadioButton;
import android.widget.RadioGroup;
import android.widget.Switch;
import android.preference.PreferenceManager;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.core.content.res.ResourcesCompat;
import androidx.fragment.app.Fragment;
import androidx.recyclerview.widget.RecyclerView;

import org.dolphinemu.dolphinemu.R;
import org.dolphinemu.dolphinemu.NativeLibrary;
import org.dolphinemu.dolphinemu.activities.EmulationActivity;
import org.dolphinemu.dolphinemu.features.settings.model.Settings;
import org.dolphinemu.dolphinemu.features.settings.model.view.SliderSelectorSetting;
import org.dolphinemu.dolphinemu.features.settings.model.BooleanSetting;
import org.dolphinemu.dolphinemu.features.settings.model.IntSetting;
import org.dolphinemu.dolphinemu.features.settings.model.view.CheckBoxSetting;
import org.dolphinemu.dolphinemu.features.settings.model.view.InvertedCheckBoxSetting;
import org.dolphinemu.dolphinemu.features.settings.model.view.SettingsItem;
import org.dolphinemu.dolphinemu.ui.DividerItemDecoration;

public class QuickSettingsFragment extends Fragment implements SettingsFragmentView
{
  private static final String VANGUARD_KILLSWITCH_KEY =
      "angard_vanguard_killswitch_enabled";

  private EmulationActivity mActivity;
  private SettingsAdapter mAdapter;
  private ArrayList<SettingsItem> mSettingsList;

  private boolean mEmergencyStopped = false;
  private boolean mAudioCorruptionEnabled = false;
  private int mSelectedTarget = 0;
  private int mSelectedEngine = 0;
  private int mSelectedList = 6;
  private int mIntensity = 0;

  private static final int[] ENGINE_IDS =
      {
          R.id.angard_engine_vector,
          R.id.angard_engine_pipe,
          R.id.angard_engine_nightmare,
          R.id.angard_engine_hellgenie
      };

  private static final String[] ENGINE_NAMES =
      {
          "VECTOR",
          "PIPE",
          "NIGHTMARE",
          "HELLGENIE"
      };

  private static final int[] LIST_IDS =
      {
          R.id.angard_engine_giga,
          R.id.angard_engine_nop,
          R.id.angard_engine_float_math,
          R.id.angard_engine_float_divide,
          R.id.angard_engine_one,
          R.id.angard_engine_two,
          R.id.angard_engine_extended
      };

  private static final String[] LIST_NAMES =
      {
          "GIGA",
          "NOP",
          "FLOAT MATH",
          "FLOAT DIVIDE",
          "ONE",
          "TWO",
          "EXTENDED"
      };

  private Button[] mEngineButtons;
  private Button[] mListButtons;

  public static QuickSettingsFragment newInstance()
  {
    return new QuickSettingsFragment();
  }

  @Override
  public void onAttach(@NonNull Context context)
  {
    super.onAttach(context);
    mActivity = (EmulationActivity) context;
  }

  @Override
  public void onCreate(@Nullable Bundle savedInstanceState)
  {
    super.onCreate(savedInstanceState);
    mAdapter = new SettingsAdapter(this, getContext());
  }

  @Override
  public View onCreateView(@NonNull LayoutInflater inflater,
                           @Nullable ViewGroup container,
                           @Nullable Bundle savedInstanceState)
  {
    return inflater.inflate(R.layout.fragment_quick_settings, container, false);
  }

  @Override
  public void onViewCreated(@NonNull View view,
                            @Nullable Bundle savedInstanceState)
  {
    super.onViewCreated(view, savedInstanceState);

    view.findViewById(R.id.open_settings).setOnClickListener(v ->
    {
      SettingsActivity.launch(requireActivity(), MenuTag.CONFIG);
      mActivity.closeSubmenu();
    });

    RecyclerView recyclerView = view.findViewById(R.id.list_quick_settings);
    recyclerView.setAdapter(mAdapter);

    Resources.Theme theme = getResources().newTheme();
    theme.applyStyle(R.style.QuickSettingsList, true);

    recyclerView.addItemDecoration(new DividerItemDecoration(
        ResourcesCompat.getDrawable(
            getResources(), R.drawable.line_divider, theme)));

    loadSettingsList();
    showSettingsList(mSettingsList);

    SeekBar intensity = view.findViewById(R.id.angard_intensity);
    TextView intensityLabel =
        view.findViewById(R.id.angard_intensity_label);

    Button blast = view.findViewById(R.id.angard_manual_blast);
    Button corruptAudio = view.findViewById(R.id.angard_corrupt_audio);
    Button emergencyStop =
        view.findViewById(R.id.angard_emergency_stop);

    LinearLayout panel = view.findViewById(R.id.angard_panel);

    // Vanguard Killswitch preference.
    SharedPreferences preferences =
        PreferenceManager.getDefaultSharedPreferences(requireContext());

    Switch vanguardSwitch = new Switch(requireContext());
    vanguardSwitch.setText("VANGUARD KILLSWITCH");
    vanguardSwitch.setTextColor(0xFFFFFFFF);
    vanguardSwitch.setTextSize(14);
    vanguardSwitch.setPadding(8, 12, 8, 12);

    boolean killswitchEnabled =
        preferences.getBoolean(VANGUARD_KILLSWITCH_KEY, true);

    vanguardSwitch.setChecked(killswitchEnabled);

    vanguardSwitch.setOnCheckedChangeListener((button, enabled) ->
    {
      preferences.edit()
          .putBoolean(VANGUARD_KILLSWITCH_KEY, enabled)
          .apply();

      Toast.makeText(requireContext(),
          enabled
              ? "Vanguard Killswitch enabled"
              : "Vanguard Killswitch disabled",
          Toast.LENGTH_SHORT).show();
    });

    int emergencyPosition = panel.indexOfChild(emergencyStop);
    panel.addView(vanguardSwitch, emergencyPosition + 1);

    intensity.setMax(500);
    intensity.setProgress(250);
    mIntensity = 0;
    intensityLabel.setText("Blast intensity: 0");

    intensity.setOnSeekBarChangeListener(
        new SeekBar.OnSeekBarChangeListener()
        {
          @Override
          public void onProgressChanged(
              SeekBar seekBar, int progress, boolean fromUser)
          {
            mIntensity = progress - 250;

            String intensityText = mIntensity > 0
                ? "+" + mIntensity
                : String.valueOf(mIntensity);

            intensityLabel.setText("Blast intensity: " + intensityText);

            if (fromUser)
            {
              applyEngineSettings();

              if (mAudioCorruptionEnabled && !mEmergencyStopped)
              {
                NativeLibrary.angardSetAudioCorruptionIntensity(
                    Math.abs(mIntensity) * 80);
              }
            }
          }

          @Override
          public void onStartTrackingTouch(SeekBar seekBar) {}

          @Override
          public void onStopTrackingTouch(SeekBar seekBar) {}
        });

    TextView targetLabel = new TextView(requireContext());
    targetLabel.setText("CORRUPTION TARGET");
    targetLabel.setTextColor(0xFFFFFFFF);
    targetLabel.setTextSize(14);
    targetLabel.setPadding(0, 12, 0, 4);

    RadioGroup targetSelector = new RadioGroup(requireContext());
    targetSelector.setOrientation(RadioGroup.HORIZONTAL);

    String[] targets = {"RAM", "EXRAM", "BOTH"};

    for (int i = 0; i < targets.length; i++)
    {
      RadioButton option = new RadioButton(requireContext());
      option.setId(i + 1);
      option.setText(targets[i]);
      option.setTextColor(0xFFFFFFFF);
      targetSelector.addView(option);
    }

    targetSelector.check(1);

    targetSelector.setOnCheckedChangeListener((group, checkedId) ->
    {
      if (checkedId >= 1 && checkedId <= 3)
        mSelectedTarget = checkedId - 1;
    });

    int blastPosition = panel.indexOfChild(blast);

    panel.addView(targetLabel, blastPosition);
    panel.addView(targetSelector, blastPosition + 1);

    setupEngineButtons(view);

    blast.setOnClickListener(v ->
    {
      if (mEmergencyStopped)
      {
        Toast.makeText(requireContext(),
            "ANGARD is emergency stopped",
            Toast.LENGTH_SHORT).show();
        return;
      }

      if (!NativeLibrary.IsRunning())
      {
        Toast.makeText(requireContext(),
            "No emulation is running",
            Toast.LENGTH_SHORT).show();
        return;
      }

      if (mIntensity == 0)
      {
        Toast.makeText(requireContext(),
            "Intensity is 0 — nothing to corrupt",
            Toast.LENGTH_SHORT).show();
        return;
      }

      int changed = NativeLibrary.angardManualBlast(
          mIntensity, mSelectedTarget);

      Toast.makeText(requireContext(),
          "ANGARD changed " + changed + " memory bytes",
          Toast.LENGTH_LONG).show();
    });

    corruptAudio.setOnClickListener(v ->
    {
      if (mEmergencyStopped)
      {
        Toast.makeText(requireContext(),
            "ANGARD is emergency stopped",
            Toast.LENGTH_SHORT).show();
        return;
      }

      if (!NativeLibrary.IsRunning())
      {
        Toast.makeText(requireContext(),
            "No emulation is running",
            Toast.LENGTH_SHORT).show();
        return;
      }

      if (!mAudioCorruptionEnabled)
      {
        if (mIntensity == 0)
        {
          Toast.makeText(requireContext(),
              "Intensity is 0 — nothing to corrupt",
              Toast.LENGTH_SHORT).show();
          return;
        }

        int audioIntensity = Math.abs(mIntensity) * 80;

        NativeLibrary.angardSetAudioCorruptionIntensity(audioIntensity);

        int changed = NativeLibrary.angardManualBlast(
            mIntensity, mSelectedTarget);

        mAudioCorruptionEnabled = true;
        corruptAudio.setText("STOP AUDIO CORRUPTION");

        Toast.makeText(requireContext(),
            "Audio corruption enabled. Changed " + changed
                + " memory bytes.",
            Toast.LENGTH_LONG).show();
      }
      else
      {
        NativeLibrary.angardSetAudioCorruptionIntensity(0);

        mAudioCorruptionEnabled = false;
        corruptAudio.setText("CORRUPT AUDIO");

        Toast.makeText(requireContext(),
            "Audio corruption disabled",
            Toast.LENGTH_SHORT).show();
      }
    });

    emergencyStop.setOnClickListener(v ->
    {
      mEmergencyStopped = !mEmergencyStopped;

      NativeLibrary.angardSetEmergencyStop(mEmergencyStopped);

      if (mEmergencyStopped)
      {
        NativeLibrary.angardSetAudioCorruptionIntensity(0);
        mAudioCorruptionEnabled = false;
        corruptAudio.setText("CORRUPT AUDIO");

        emergencyStop.setText("RESUME CORRUPTION");

        Toast.makeText(requireContext(),
            "ANGARD emergency stop enabled",
            Toast.LENGTH_SHORT).show();
      }
      else
      {
        emergencyStop.setText("EMERGENCY STOP");

        Toast.makeText(requireContext(),
            "ANGARD corruption resumed",
            Toast.LENGTH_SHORT).show();

        applyEngineSettings();
      }
    });
  }

  private void setupEngineButtons(View view)
  {
    mEngineButtons = new Button[ENGINE_IDS.length];

    for (int i = 0; i < ENGINE_IDS.length; i++)
    {
      final int engineIndex = i;
      Button button = view.findViewById(ENGINE_IDS[i]);

      mEngineButtons[i] = button;

      if (button == null)
        continue;

      button.setOnClickListener(v ->
      {
        if (mEmergencyStopped)
        {
          Toast.makeText(requireContext(),
              "ANGARD is emergency stopped",
              Toast.LENGTH_SHORT).show();
          return;
        }

        mSelectedEngine = engineIndex;
        applyEngineSettings();
        updateEngineButtonStates();

        Toast.makeText(requireContext(),
            ENGINE_NAMES[engineIndex] + " engine selected",
            Toast.LENGTH_SHORT).show();
      });
    }

    mListButtons = new Button[LIST_IDS.length];

    for (int i = 0; i < LIST_IDS.length; i++)
    {
      final int listIndex = i;
      Button button = view.findViewById(LIST_IDS[i]);

      mListButtons[i] = button;

      if (button == null)
        continue;

      button.setOnClickListener(v ->
      {
        if (mEmergencyStopped)
        {
          Toast.makeText(requireContext(),
              "ANGARD is emergency stopped",
              Toast.LENGTH_SHORT).show();
          return;
        }

        mSelectedList = listIndex;
        applyEngineSettings();
        updateListButtonStates();

        Toast.makeText(requireContext(),
            LIST_NAMES[listIndex] + " list selected",
            Toast.LENGTH_SHORT).show();
      });
    }

    updateEngineButtonStates();
    updateListButtonStates();
    applyEngineSettings();
  }

  private void applyEngineSettings()
  {
    if (mEmergencyStopped)
      return;

    NativeLibrary.angardSetEngine(
        mSelectedEngine,
        mSelectedList,
        mSelectedList,
        Math.abs(mIntensity));
  }

  private void updateEngineButtonStates()
  {
    if (mEngineButtons == null)
      return;

    for (int i = 0; i < mEngineButtons.length; i++)
    {
      Button button = mEngineButtons[i];

      if (button == null)
        continue;

      boolean selected = i == mSelectedEngine;

      button.setText(ENGINE_NAMES[i] + (selected ? " ON" : " OFF"));
      button.setAlpha(selected ? 1.0f : 0.65f);
    }
  }

  private void updateListButtonStates()
  {
    if (mListButtons == null)
      return;

    for (int i = 0; i < mListButtons.length; i++)
    {
      Button button = mListButtons[i];

      if (button == null)
        continue;

      boolean selected = i == mSelectedList;

      button.setText(LIST_NAMES[i] + (selected ? " ON" : " OFF"));
      button.setAlpha(selected ? 1.0f : 0.65f);
    }
  }

  @Override
  public void onDetach()
  {
    super.onDetach();
    mActivity = null;
  }

  @Override
  public void onSettingsFileLoaded(Settings settings) {}

  @Override
  public void showSettingsList(ArrayList<SettingsItem> settingsList)
  {
    mAdapter.setSettings(settingsList);
  }

  @Override
  public void loadDefaultSettings() {}

  @Override
  public SettingsAdapter getAdapter()
  {
    return mAdapter;
  }

  @Override
  public void loadSubMenu(MenuTag menuKey) {}

  @Override
  public void showToastMessage(String message)
  {
    Toast.makeText(getContext(), message, Toast.LENGTH_LONG).show();
  }

  @Override
  public Settings getSettings()
  {
    return mActivity.getSettings();
  }

  @Override
  public void onSettingChanged()
  {
    if (mActivity != null)
      mActivity.refreshHotkeyOverlay();
  }

  @Override
  public void onGcPadSettingChanged(MenuTag menuTag, int value) {}

  @Override
  public void onWiimoteSettingChanged(MenuTag menuTag, int value) {}

  @Override
  public void onExtensionSettingChanged(MenuTag menuTag, int value) {}

  private void loadSettingsList()
  {
    ArrayList<SettingsItem> sl = new ArrayList<>();
    Context context = getContext();

    sl.add(new SliderSelectorSetting(context,
        IntSetting.GFX_EFB_SCALE,
        R.string.internal_resolution, 0, 0,
        R.array.internalResolutionValues, "x", 0.01f));

    sl.add(new InvertedCheckBoxSetting(context,
        BooleanSetting.GFX_HACK_EFB_ACCESS_ENABLE,
        R.string.skip_efb_access, 0));

    sl.add(new InvertedCheckBoxSetting(context,
        BooleanSetting.GFX_HACK_EFB_EMULATE_FORMAT_CHANGES,
        R.string.ignore_format_changes, 0));

    sl.add(new CheckBoxSetting(context,
        BooleanSetting.GFX_HACK_SKIP_EFB_COPY_TO_RAM,
        R.string.efb_copy_method, 0));

    sl.add(new CheckBoxSetting(context,
        BooleanSetting.GFX_HACK_DEFER_EFB_COPIES,
        R.string.defer_efb_copies, 0));

    mSettingsList = sl;
  }
}
