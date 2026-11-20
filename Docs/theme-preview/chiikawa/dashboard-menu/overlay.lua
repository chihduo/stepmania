-- Preview the pending C++ text change using an existing executable. The only
-- visual override is removing its old selection prefix; styles come from the
-- real theme. Do not ship this observer as part of the runtime theme.
local previous
local function quote(s)
	return '"' .. s:gsub('\\', '\\\\'):gsub('"', '\\"'):gsub('\n', '\\n') .. '"'
end
return Def.Actor {
	OnCommand=function(self) self:queuecommand("Observe") end,
	ObserveCommand=function(self)
		local screen=SCREENMAN:GetTopScreen()
		if screen and screen:GetName()=="ScreenDashboardUpload" then
			local rows={}
			for i=1,5 do
				local actor=screen:GetChild("DashboardAction"..i)
				actor:settext((actor:GetText():gsub("^>  ", "")))
				local c=actor:GetDiffuse()
				rows[#rows+1]=string.format(
					'{"text":%s,"zoom":%.3f,"height":%.3f,"unzoomed_height":%.3f,"width":%.3f,"x":%.3f,"y":%.3f,"color":[%.3f,%.3f,%.3f,%.3f]}',
					quote(actor:GetText()),actor:GetZoomY(),actor:GetZoomedHeight(),actor:GetHeight(),
					actor:GetZoomedWidth(),actor:GetX(),actor:GetY(),c[1],c[2],c[3],c[4])
			end
			local text='['..table.concat(rows, ',')..']'
			if text~=previous then
				local file=RageFileUtil.CreateRageFile()
				if file:Open('/Save/menu-preview.json',2) then file:Write(text);file:Close() end
				file:destroy()
				previous=text
			end
		end
		self:sleep(.05):queuecommand("Observe")
	end
}
