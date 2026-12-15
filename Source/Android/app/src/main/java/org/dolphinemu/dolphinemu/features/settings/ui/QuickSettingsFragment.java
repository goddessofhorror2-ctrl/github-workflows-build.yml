
package org.dolphinemu.dolphinemu.features.settings.ui;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.Map;

import android.content.Context;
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
  private EmulationActivity mActivity;
  private SettingsAdapter mAdapter;
  private ArrayList<SettingsItem> mSettingsList;

  private boolean mEmergencyStopped = false;
  private int mSelectedTarget = 0;

  private final Map<Integer, Boolean> mEngineStates = new HashMap<>();

  private static final int[] ENGINE_IDS =
      {
          R.id.angard_engine_vector,
          R.id.angard_engine_pipe,
          R.id.angard_engine_nightmare,
          R.id.angard_engine_hellgenie,
          R.id.angard_engine_giga,
          R.id.angard_engine_nop,
          R.id.angard_engine_float_math,
          R.id.angard_engine_float_divide,
          R.id.angard_engine_one,
          R.id.angard_engine_two,
          R.id.angard_engine_extended
      };

  private static final String[] ENGINE_NAMES =
      {
          "VECTOR",
          "PIPE",
          "NIGHTMARE",
          "HELLGENIE",
          "GIGA",
          "NOP",
          "FLOAT MATH",
          "FLOAT DIVIDE",
          "ONE",
          "TWO",
          "EXTENDED"
      };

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
    Button emergencyStop =
        view.findViewById(R.id.angard_emergency_stop);

    LinearLayout panel = view.findViewById(R.id.angard_panel);

    intensity.setMax(19999);
    intensity.setProgress(0);

    intensity.setOnSeekBarChangeListener(
        new SeekBar.OnSeekBarChangeListener()
        {
          @Override
          public void onProgressChanged(
              SeekBar seekBar, int progress, boolean fromUser)
          {
            intensityLabel.setText(
                "Blast intensity: " + (progress + 1));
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

      int level = intensity.getProgress() + 1;

      int changed = NativeLibrary.angardManualBlast(
          level, mSelectedTarget);

      Toast.makeText(requireContext(),
          "ANGARD changed " + changed + " RAM bytes",
          Toast.LENGTH_LONG).show();
    });

    emergencyStop.setOnClickListener(v ->
    {
      mEmergencyStopped = !mEmergencyStopped;

      NativeLibrary.angardSetEmergencyStop(mEmergencyStopped);

      if (mEmergencyStopped)
      {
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
      }
    });
  }

  private void setupEngineButtons(View view)
  {
    for (int i = 0; i < ENGINE_IDS.length; i++)
    {
      final int engineId = ENGINE_IDS[i];
      final String engineName = ENGINE_NAMES[i];

      Button engineButton = view.findViewById(engineId);

      if (engineButton == null)
        continue;

      mEngineStates.put(engineId, false);

      engineButton.setText(engineName + " OFF");
      engineButton.setAlpha(0.65f);

      engineButton.setOnClickListener(v ->
      {
        boolean enabled =
            !Boolean.TRUE.equals(mEngineStates.get(engineId));

        mEngineStates.put(engineId, enabled);

        if (enabled)
        {
          engineButton.setText(engineName + " ON");
          engineButton.setAlpha(1.0f);
        }
        else
        {
          engineButton.setText(engineName + " OFF");
          engineButton.setAlpha(0.65f);
        }

        Toast.makeText(requireContext(),
            engineName + (enabled ? " selected" : " disabled")
                + " — native engine connection pending",
            Toast.LENGTH_SHORT).show();
      });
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
