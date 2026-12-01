local showRate = THEME:GetMetric("GameplayRateDisplay", "ChangedCommand")

local function HideRate(self)
	self:finishtweening():stopeffect():diffusealpha(0):visible(false)
end

return Def.ActorFrame {
	InitCommand = function(self)
		-- Leave the bottom row free for the profile name in ScreenSystemLayer.
		self:xy(SCREEN_LEFT + 16, SCREEN_BOTTOM - 40):zoom(1.5)
	end,
	LoadFont("ScreenGameplay", "playback rate") .. {
		Name = "Rate",
		InitCommand = function(self)
			self:horizalign(left):vertalign(bottom):shadowlength(0)
			self:textglowmode("TextGlowMode_Inner")
			HideRate(self)
		end,
		RateChangedCommand = function(self, param)
			-- Keep nonstandard rates precise while showing ordinary steps as 1.1x.
			local rate = string.format("%.3f", param.Rate):gsub("0+$", ""):gsub("%.$", ".0")
			local steps = GAMESTATE:GetCurrentSteps(GAMESTATE:GetMasterPlayerNumber())
			local verified = steps and steps:GetPadVersionRate() or 0
			local label = rate .. "x"
			if verified > 0 and math.abs(verified-param.Rate) > 0.0001 then
				label = label .. string.format("  (pad verified at %.2fx)", verified)
			end
			self:finishtweening():stopeffect():visible(true):settext(label)
			self:diffuse(JudgmentLineToColor("JudgmentLine_W1"))
			self:strokecolor(JudgmentLineToStrokeColor("JudgmentLine_W1"))
			-- Keep the pop and glow on the child, with no fade-out during this song.
			showRate(self)
		end,
		ResetCommand = HideRate,
		OffCommand = HideRate,
	}
}
